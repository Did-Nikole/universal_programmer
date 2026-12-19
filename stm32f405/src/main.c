#include "board_pins.h"
#include "boot_status.h"
#include "i2c_eeprom.h"
#include "menu_fsm.h"
#include "oled_ssd1306.h"
#include "report_log.h"
#include "target_jtag.h"
#include "target_spi_i2c.h"
#include "target_swd.h"
#include "target_updi.h"
#include "upkg_stream.h"
#include "ws2812b.h"

#include <stdio.h>
#include <string.h>

static menu_fsm_t   g_menu;
static ws2812_fsm_t g_led;
static char         g_last_report_line[160] = "No reports yet";

static uint8_t run_self_test(void) {
    /* 1. Verify OLED responds on I2C1 */
    if (oled_init() != 0) {
        return 1U; /* Error code 1: Self-test failure */
    }
    /* 2. Verify 12V HV boost is OFF at idle (< 6.0V residual) */
    if (board_read_hv12_mv() > 6000UL) {
        return 1U;
    }
    /* 3. Verify microSD card is inserted */
    if (!board_sd_present()) {
        return 2U; /* Error code 2: microSD missing */
    }
    return 0U;
}

static void render_oled(uint32_t vref_mv) {
    char line[32];
    oled_clear();

    snprintf(line, sizeof(line), "%s %lu.%02luV P:%lu",
             menu_mode_name(g_menu.mode),
             (unsigned long)(vref_mv / 1000UL),
             (unsigned long)((vref_mv % 1000UL) / 10UL),
             (unsigned long)g_menu.batch_pass);
    oled_draw_text(0U, 0U, line);

    switch (g_menu.screen) {
        case MENU_SCREEN_HOME:
            snprintf(line, sizeof(line), "> %s",
                     menu_home_item_name((home_menu_item_t)g_menu.cursor));
            oled_draw_text(0U, 16U, line);
            snprintf(line, sizeof(line), "Act: %s", menu_action_name(g_menu.action));
            oled_draw_text(0U, 32U, line);
            oled_draw_text(0U, 52U, "[Hold PROG 2s]");
            break;

        case MENU_SCREEN_HOLD_ARMING:
            oled_draw_text(0U, 18U, "HOLD PROG TO ARM...");
            oled_draw_progress_bar(4U, 34U, 120U, 14U, g_menu.prog_hold_pct);
            break;

        case MENU_SCREEN_EXECUTING:
            oled_draw_text(0U, 24U, "EXECUTING...");
            break;

        case MENU_SCREEN_MSC_ACTIVE:
            oled_draw_text(0U, 20U, "USB MSC ACTIVE");
            oled_draw_text(0U, 36U, "Click Enc to Exit");
            break;

        case MENU_SCREEN_LAST_REPORT:
            oled_draw_text(0U, 16U, "LAST REPORT:");
            oled_draw_text(0U, 30U, g_last_report_line);
            break;

        case MENU_SCREEN_DUT_POWER:
            oled_draw_text(0U, 16U, "DUT POWER (OPT):");
            oled_draw_text(0U, 32U, menu_dut_power_name(g_menu.dut_power));
            break;

        default:
            oled_draw_text(0U, 24U, menu_action_name(g_menu.action));
            break;
    }

    (void)oled_flush();
}

static void execute_selected_action(void) {
    uint32_t t_start = board_millis();
    uint32_t vref_mv = board_read_vref_mv();
    uint8_t  err = 0U;
    uint32_t idcode = 0U;

    g_led.state = LED_STATE_PROGRAMMING_BLUE;
    g_led.error_code = 0U;
    ws2812_fsm_update(&g_led, t_start);
    render_oled(vref_mv);

    /* Safety interlock: if optional DNP DUT power is requested, refuse if external VREF > 300 mV */
    if (menu_dut_power_mv(g_menu.dut_power) > 0UL && vref_mv > 300UL) {
        err = 4U; /* Error code 4: External DUT power detected — refuse back-powering */
    } else if (vref_mv < 1100UL || vref_mv > 5550UL) {
        err = 4U; /* Error code 4: Target VREF out of bounds */
    } else if (g_menu.mode == MODE_UPDI_HV12) {
        if (updi_hv_unlock_pulse(500U) != 0) {
            err = 5U; /* Error code 5: 12V HV boost fault */
        } else {
            updi_init(115200UL);
        }
    } else if (g_menu.mode == MODE_JTAG) {
        if (jtag_read_idcode(&idcode) != 0) {
            err = 6U; /* Error code 6: Target not detected */
        }
        jtag_tristate();
    } else if (g_menu.mode == MODE_SPI_FLASH) {
        if (spi_flash_read_jedec_id(&idcode) != 0) {
            err = 6U;
        }
        target_spi_tristate();
    } else if (g_menu.mode == MODE_AVR_ISP) {
        if (avr_isp_read_signature(&idcode) != 0) {
            err = 6U;
        }
        target_spi_tristate();
    } else if (g_menu.mode == MODE_I2C_EEPROM) {
        target_i2c_init(1U); /* Enable switchable 4.7k pull-ups on PB9 */
        if (i2c_eeprom_probe(0x50U) != 0) {
            err = 6U;
        }
        target_i2c_tristate();
    } else {
        if (swd_connect(&idcode) != 0) {
            err = 6U; /* Error code 6: Target not detected */
        }
        swd_tristate();
    }

    updi_tristate();

    /* Format timestamped CSV report line (ready to append to root <pkg>_report.csv via FatFs) */
    rtc_datetime_t dt;
    board_rtc_get(&dt);

    report_entry_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.year = dt.year;
    rep.month = dt.month;
    rep.day = dt.day;
    rep.hour = dt.hour;
    rep.minute = dt.minute;
    rep.second = dt.second;
    if (g_menu.serial_enabled && err == 0U) {
        (void)report_format_serial("SN-", g_menu.next_serial, 6U,
                                   rep.device_serial, sizeof(rep.device_serial));
    }
    rep.passed = (err == 0U) ? 1U : 0U;
    strncpy(rep.action, menu_action_name(g_menu.action), sizeof(rep.action) - 1U);
    strncpy(rep.protocol, menu_mode_name(g_menu.mode), sizeof(rep.protocol) - 1U);
    rep.chip_id = idcode;
    rep.vref_mv = vref_mv;
    rep.hv_pulse = (g_menu.mode == MODE_UPDI_HV12) ? 1U : 0U;
    rep.error_code = err;
    rep.duration_ms = board_millis() - t_start;
    uint32_t unix_ts = report_datetime_to_unix(dt.year, dt.month, dt.day,
                                               dt.hour, dt.minute, dt.second);
    (void)report_format_log_line(unix_ts, (err == 0U) ? "success" : "error",
                                 &rep, g_last_report_line, sizeof(g_last_report_line));

    if (err == 0U) {
        g_led.state = LED_STATE_READY_GREEN;
        g_led.error_code = 0U;
        board_buzzer_beep(2400UL, 80UL);
        board_delay_ms(40UL);
        board_buzzer_beep(3000UL, 100UL);
    } else {
        g_led.state = LED_STATE_ERROR_RED_BLINK;
        g_led.error_code = err;
        board_buzzer_beep(600UL, 250UL);
    }
    menu_fsm_on_action_complete(&g_menu, (err == 0U) ? 1U : 0U, err);
}

int main(void) {
    board_init();
    swd_tristate();
    jtag_tristate();
    updi_tristate();
    menu_fsm_init(&g_menu);

    /* Read and clear any SD-bootflasher diagnostic code from RTC->BKP0R. */
    (void)check_bootloader_status();
    eeprom_i2c_init();

    uint8_t st = run_self_test();
    if (st == 0U) {
        (void)app_acknowledge_successful_boot();
        g_led.state = LED_STATE_READY_GREEN;
        g_led.error_code = 0U;
        board_buzzer_beep(2200UL, 60UL);
    } else {
        g_led.state = LED_STATE_ERROR_RED_BLINK;
        g_led.error_code = st;
    }

    uint8_t  prev_enc_btn = 0U;
    uint32_t last_ui_ms = 0U;

    while (1) {
        uint32_t now = board_millis();
        int16_t  enc_delta = board_encoder_delta();
        uint8_t  enc_down = board_encoder_pressed();
        uint8_t  enc_click = (enc_down && !prev_enc_btn) ? 1U : 0U;
        prev_enc_btn = enc_down;

        uint8_t prog_down = board_prog_button_pressed();
        menu_fsm_tick(&g_menu, enc_delta, enc_click, prog_down, now);

        if (g_menu.screen == MENU_SCREEN_HOLD_ARMING) {
            g_led.state = LED_STATE_PROGRAMMING_BLUE;
        } else if (g_menu.screen == MENU_SCREEN_MSC_ACTIVE) {
            g_led.state = LED_STATE_WAITING_AMBER;
        }

        if (g_menu.evt_trigger_action) {
            execute_selected_action();
        }
        if (g_menu.evt_run_self_test) {
            uint8_t res = run_self_test();
            g_led.state = (res == 0U) ? LED_STATE_READY_GREEN : LED_STATE_ERROR_RED_BLINK;
            g_led.error_code = res;
        }

        if ((now - last_ui_ms) >= 50UL) {
            last_ui_ms = now;
            ws2812_fsm_update(&g_led, now);
            render_oled(board_read_vref_mv());
        }
    }
    return 0;
}
