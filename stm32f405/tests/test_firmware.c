#include "boot_state.h"
#include "menu_fsm.h"
#include "report_log.h"
#include "upkg_stream.h"
#include "ws2812b.h"

#include <stdio.h>
#include <string.h>

static int g_failures = 0;

static void check(int cond, const char *expr, int line) {
    if (!cond) {
        fprintf(stderr, "FAIL [line %d]: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(x) check((x) != 0, #x, __LINE__)

static void test_upkg_stream(void) {
    const uint8_t vec[] = "123456789";
    CHECK(upkg_crc32_update(0U, vec, 9U) == 0xCBF43926UL);

    /* Build a minimal valid 512-byte ustar header */
    uint8_t hdr[512];
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr + 0, "manifest.json", 13U);
    memcpy(hdr + 124, "00000000100", 11U); /* 64 bytes octal */
    memset(hdr + 148, ' ', 8U);
    hdr[156] = '0';
    memcpy(hdr + 257, "ustar", 6U);
    uint32_t sum = 0U;
    for (size_t i = 0; i < 512U; ++i) sum += hdr[i];
    snprintf((char *)(hdr + 148), 7U, "%06o", (unsigned)sum);
    hdr[155] = ' ';

    upkg_tar_entry_t entry;
    CHECK(upkg_parse_tar_header(hdr, 0U, &entry) == 1);
    CHECK(strcmp(entry.name, "manifest.json") == 0);
    CHECK(entry.data_offset == 512U);
    CHECK(entry.size == 64U);

    /* Corrupt checksum */
    hdr[0] = 'X';
    CHECK(upkg_parse_tar_header(hdr, 0U, &entry) == -1);

    /* Zero EOF block */
    memset(hdr, 0, sizeof(hdr));
    CHECK(upkg_parse_tar_header(hdr, 1024U, &entry) == 0);

    /* Zero-alloc manifest.json parsing */
    const char *json =
        "{\n"
        "  \"format_version\": 1,\n"
        "  \"name\": \"motor_ctrl_v2\",\n"
        "  \"protocol\": \"updi\",\n"
        "  \"target_family\": \"attiny1616\",\n"
        "  \"expected_idcode\": \"0x1E9421\",\n"
        "  \"vref_min_mv\": 3000,\n"
        "  \"vref_max_mv\": 5200,\n"
        "  \"hv_updi_unlock\": true,\n"
        "  \"serial\": { \"enabled\": true, \"address\": \"0x1300\", \"format\": \"ascii\", \"prefix\": \"AT-\", \"start\": 10, \"width\": 5 },\n"
        "  \"payload\": { \"file\": \"firmware.bin\", \"base_address\": \"0x00000000\", \"size\": 4096, \"crc32\": \"0x12345678\" }\n"
        "}\n";
    upkg_manifest_t m;
    CHECK(upkg_parse_manifest_json(json, strlen(json), &m) == 0);
    CHECK(m.protocol == UPKG_PROTO_UPDI);
    CHECK(m.hv_updi_unlock == 1U);
    CHECK(m.has_expected_idcode == 1U && m.expected_idcode == 0x1E9421UL);
    CHECK(m.serial.enabled == 1U && strcmp(m.serial.prefix, "AT-") == 0 && m.serial.start == 10U);
    CHECK(m.payload_size == 4096U && m.payload_crc32 == 0x12345678UL);
}

static void test_report_log(void) {
    char sn[32];
    CHECK(report_format_serial("MC2-", 42UL, 6U, sn, sizeof(sn)) > 0);
    CHECK(strcmp(sn, "MC2-000042") == 0);

    report_entry_t e;
    memset(&e, 0, sizeof(e));
    e.year = 2026; e.month = 12; e.day = 17;
    e.hour = 13; e.minute = 45; e.second = 9;
    strcpy(e.device_serial, sn);
    e.passed = 1U;
    strcpy(e.action, "PROGRAM");
    strcpy(e.package, "motor_ctrl_v2.upkg");
    strcpy(e.protocol, "SWD");
    strcpy(e.target_family, "STM32G431");
    e.chip_id = 0x2BA01477UL;
    strcpy(e.device_uid, "003A0021-3132510A-20363851");
    e.vref_mv = 3300UL;
    e.duration_ms = 1250UL;
    e.payload_crc32 = 0x9F2A11C4UL;

    char csv[512];
    strcpy(csv, report_csv_header_line());
    char row[256];
    CHECK(report_format_csv_line(&e, row, sizeof(row)) > 0);
    strcat(csv, row);

    char last[256];
    CHECK(report_extract_last_line(csv, strlen(csv), last, sizeof(last)) == 0);
    CHECK(strncmp(last, "2026-12-17,13:45:09,MC2-000042,PASS,PROGRAM,", 44U) == 0);

    /* Unified /programming.log Unix-timestamped line */
    uint32_t ts = report_datetime_to_unix(2026, 12, 18, 0, 0, 0);
    CHECK(ts > 1797000000UL);
    char logline[256];
    CHECK(report_format_log_line(ts, "success", &e, logline, sizeof(logline)) > 0);
    CHECK(strstr(logline, "[success] PROGRAM pkg=motor_ctrl_v2.upkg") != NULL);
    CHECK(strstr(logline, "serial=MC2-000042") != NULL);
    CHECK(report_extract_last_line(logline, strlen(logline), last, sizeof(last)) == 0);
    CHECK(strstr(last, "[success] PROGRAM") != NULL);
}

static void test_menu_fsm(void) {
    menu_fsm_t m;
    menu_fsm_init(&m);
    m.serial_enabled = 1U;
    m.next_serial = 100UL;

    /* EC11 click on HOME enters submenu — never triggers programming */
    menu_fsm_tick(&m, 0, 1U, 0U, 100UL);
    CHECK(m.screen == MENU_SCREEN_SELECT_SOURCE);
    CHECK(m.evt_trigger_action == 0U);
    menu_fsm_tick(&m, 0, 1U, 0U, 150UL); /* back to HOME */
    CHECK(m.screen == MENU_SCREEN_HOME);

    /* Dedicated PROG button held < 2.0 s cancels safely */
    menu_fsm_tick(&m, 0, 0U, 1U, 1000UL);
    CHECK(m.screen == MENU_SCREEN_HOLD_ARMING);
    menu_fsm_tick(&m, 0, 0U, 1U, 2000UL);
    CHECK(m.prog_hold_pct == 50U);
    menu_fsm_tick(&m, 0, 0U, 0U, 2100UL); /* released early */
    CHECK(m.screen == MENU_SCREEN_HOME);
    CHECK(m.evt_trigger_action == 0U);

    /* Dedicated PROG button held >= 2.0 s triggers action! */
    menu_fsm_tick(&m, 0, 0U, 1U, 3000UL);
    menu_fsm_tick(&m, 0, 0U, 1U, 5000UL);
    CHECK(m.screen == MENU_SCREEN_EXECUTING);
    CHECK(m.evt_trigger_action == 1U);

    /* On PASS: batch_pass increments, serial increments, auto-shows last report */
    menu_fsm_on_action_complete(&m, 1U, 0U);
    CHECK(m.batch_pass == 1UL);
    CHECK(m.next_serial == 101UL);
    CHECK(m.screen == MENU_SCREEN_LAST_REPORT);
    CHECK(m.evt_load_last_report == 1U);

    /* On FAIL: serial does NOT increment */
    menu_fsm_on_action_complete(&m, 0U, 4U);
    CHECK(m.batch_fail == 1UL);
    CHECK(m.next_serial == 101UL);
    CHECK(m.last_error_code == 4U);

    /* Optional DNP DUT Power menu defaults OFF (0 mV) and cycles 1.8V -> 3.3V -> 5.0V */
    CHECK(m.dut_power == DUT_PWR_OFF);
    CHECK(menu_dut_power_mv(m.dut_power) == 0UL);
    menu_fsm_init(&m);
    menu_fsm_tick(&m, 3, 1U, 0U, 100UL); /* cursor -> HOME_ITEM_DUT_POWER, click */
    CHECK(m.screen == MENU_SCREEN_DUT_POWER);
    menu_fsm_tick(&m, 2, 1U, 0U, 150UL); /* OFF -> 1.8V -> 3.3V, click to save */
    CHECK(m.dut_power == DUT_PWR_3V3);
    CHECK(menu_dut_power_mv(m.dut_power) == 3300UL);
    CHECK(m.screen == MENU_SCREEN_HOME);
}

static void test_ws2812_fsm(void) {
    ws2812_fsm_t led = { LED_STATE_READY_GREEN, 0U };
    ws2812_rgb_t c = ws2812_fsm_eval(&led, 0UL);
    CHECK(c.r == 0U && c.g > 0U && c.b == 0U);

    led.state = LED_STATE_PROGRAMMING_BLUE;
    c = ws2812_fsm_eval(&led, 250UL);
    CHECK(c.b > 0U && c.r == 0U);

    /* Error code 3: 3 red blinks (0..200, 400..600, 800..1000) then 1500 ms pause */
    led.state = LED_STATE_ERROR_RED_BLINK;
    led.error_code = 3U;
    CHECK(ws2812_fsm_eval(&led, 100UL).r > 0U);  /* blink 1 ON */
    CHECK(ws2812_fsm_eval(&led, 300UL).r == 0U); /* blink 1 OFF */
    CHECK(ws2812_fsm_eval(&led, 900UL).r > 0U);  /* blink 3 ON */
    CHECK(ws2812_fsm_eval(&led, 1300UL).r == 0U);/* in 1500 ms pause */
}

static void test_boot_abi(void) {
    CHECK(sizeof(BootState_t) == 16U);
    CHECK(sizeof(UpdateTrailer_t) == 12U);
    CHECK(sizeof(AppHeader_t) == 16U);
    CHECK(boot_pack_version(1U, 2U, 3U) == 0x00010203UL);
    CHECK(APPLICATION_ADDRESS == 0x08010000UL);
    CHECK(APP_HEADER_ADDRESS == 0x08010200UL);
    CHECK(APPLICATION_MAX_SIZE == 0x000F0000UL || APPLICATION_MAX_SIZE == 0x001F0000UL);
}

int main(void) {
    test_upkg_stream();
    test_report_log();
    test_menu_fsm();
    test_ws2812_fsm();
    test_boot_abi();

    if (g_failures == 0) {
        printf("All STM32F405 firmware unit tests PASSED.\n");
        return 0;
    }
    fprintf(stderr, "%d firmware test check(s) FAILED.\n", g_failures);
    return 1;
}
