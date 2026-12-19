#include "menu_fsm.h"

#include <string.h>

void menu_fsm_init(menu_fsm_t *fsm) {
    if (!fsm) return;
    memset(fsm, 0, sizeof(*fsm));
    fsm->screen = MENU_SCREEN_HOME;
    fsm->mode = MODE_AUTO;
    fsm->action = ACTION_PROGRAM;
    fsm->next_serial = 1UL;
    fsm->auto_show_last_report = 1U;
}

static uint8_t wrap_cursor(uint8_t cur, int16_t delta, uint8_t count) {
    if (count == 0U) return 0U;
    int32_t v = (int32_t)cur + (int32_t)delta;
    while (v < 0) v += (int32_t)count;
    return (uint8_t)(v % (int32_t)count);
}

void menu_fsm_tick(menu_fsm_t *fsm,
                   int16_t enc_delta,
                   uint8_t enc_click,
                   uint8_t prog_btn_down,
                   uint32_t now_ms) {
    if (!fsm) return;

    /* Clear one-shot events at start of tick */
    fsm->evt_trigger_action = 0U;
    fsm->evt_enter_msc = 0U;
    fsm->evt_exit_msc = 0U;
    fsm->evt_run_self_test = 0U;
    fsm->evt_load_last_report = 0U;

    /* Executing state waits for completion callback */
    if (fsm->screen == MENU_SCREEN_EXECUTING) {
        return;
    }

    /* MSC mode: only EC11 click exits safely; PROG button is ignored while USB owns SD */
    if (fsm->screen == MENU_SCREEN_MSC_ACTIVE) {
        if (enc_click) {
            fsm->evt_exit_msc = 1U;
            fsm->screen = MENU_SCREEN_HOME;
        }
        return;
    }

    /* Dedicated PROG button 2.0 s push-and-hold handling (active on HOME or RESULT screens) */
    if (fsm->screen == MENU_SCREEN_HOME ||
        fsm->screen == MENU_SCREEN_RESULT ||
        fsm->screen == MENU_SCREEN_LAST_REPORT ||
        fsm->screen == MENU_SCREEN_HOLD_ARMING) {
        if (prog_btn_down) {
            if (!fsm->prog_holding) {
                fsm->prog_holding = 1U;
                fsm->prog_hold_start_ms = now_ms;
                fsm->prog_hold_pct = 0U;
                fsm->screen = MENU_SCREEN_HOLD_ARMING;
            } else {
                uint32_t elapsed = now_ms - fsm->prog_hold_start_ms;
                if (elapsed >= PROG_HOLD_DURATION_MS) {
                    fsm->prog_hold_pct = 100U;
                    fsm->prog_holding = 0U;
                    fsm->screen = MENU_SCREEN_EXECUTING;
                    fsm->evt_trigger_action = 1U;
                    return;
                }
                fsm->prog_hold_pct = (uint8_t)((elapsed * 100UL) / PROG_HOLD_DURATION_MS);
            }
            return;
        } else if (fsm->prog_holding) {
            /* Released before 2.0 s -> cancel cleanly back to HOME */
            fsm->prog_holding = 0U;
            fsm->prog_hold_pct = 0U;
            fsm->screen = MENU_SCREEN_HOME;
            return;
        }
    }

    /* EC11 Rotary Encoder: strictly for menu navigation & selection */
    switch (fsm->screen) {
        case MENU_SCREEN_HOME:
            if (enc_delta != 0) {
                fsm->cursor = wrap_cursor(fsm->cursor, enc_delta, HOME_ITEM_COUNT);
            }
            if (enc_click) {
                switch ((home_menu_item_t)fsm->cursor) {
                    case HOME_ITEM_SOURCE:
                        fsm->screen = MENU_SCREEN_SELECT_SOURCE;
                        break;
                    case HOME_ITEM_MODE:
                        fsm->screen = MENU_SCREEN_SELECT_MODE;
                        break;
                    case HOME_ITEM_ACTION:
                        fsm->screen = MENU_SCREEN_SELECT_ACTION;
                        break;
                    case HOME_ITEM_DUT_POWER:
                        fsm->screen = MENU_SCREEN_DUT_POWER;
                        break;
                    case HOME_ITEM_SERIAL:
                        fsm->screen = MENU_SCREEN_SERIAL_CFG;
                        break;
                    case HOME_ITEM_BATCH:
                        fsm->screen = MENU_SCREEN_BATCH_PROD;
                        break;
                    case HOME_ITEM_LAST_REPORT:
                        fsm->evt_load_last_report = 1U;
                        fsm->screen = MENU_SCREEN_LAST_REPORT;
                        break;
                    case HOME_ITEM_MSC_MODE:
                        fsm->evt_enter_msc = 1U;
                        fsm->screen = MENU_SCREEN_MSC_ACTIVE;
                        break;
                    case HOME_ITEM_SELF_TEST:
                        fsm->evt_run_self_test = 1U;
                        break;
                    default:
                        break;
                }
            }
            break;

        case MENU_SCREEN_SELECT_MODE:
            if (enc_delta != 0) {
                fsm->mode = (prog_mode_t)wrap_cursor((uint8_t)fsm->mode, enc_delta, MODE_COUNT);
            }
            if (enc_click) {
                fsm->screen = MENU_SCREEN_HOME;
            }
            break;

        case MENU_SCREEN_SELECT_ACTION:
            if (enc_delta != 0) {
                fsm->action = (prog_action_t)wrap_cursor((uint8_t)fsm->action, enc_delta, ACTION_COUNT);
            }
            if (enc_click) {
                fsm->screen = MENU_SCREEN_HOME;
            }
            break;

        case MENU_SCREEN_DUT_POWER:
            if (enc_delta != 0) {
                fsm->dut_power = (dut_power_preset_t)wrap_cursor((uint8_t)fsm->dut_power, enc_delta, DUT_PWR_COUNT);
            }
            if (enc_click) {
                fsm->screen = MENU_SCREEN_HOME;
            }
            break;

        case MENU_SCREEN_SERIAL_CFG:
            if (enc_delta != 0) {
                fsm->serial_enabled = (uint8_t)!fsm->serial_enabled;
            }
            if (enc_click) {
                fsm->screen = MENU_SCREEN_HOME;
            }
            break;

        case MENU_SCREEN_BATCH_PROD:
            if (enc_delta != 0) {
                fsm->auto_show_last_report = (uint8_t)!fsm->auto_show_last_report;
            }
            if (enc_click) {
                fsm->screen = MENU_SCREEN_HOME;
            }
            break;

        case MENU_SCREEN_SELECT_SOURCE:
        case MENU_SCREEN_LAST_REPORT:
        case MENU_SCREEN_RESULT:
            if (enc_click) {
                fsm->screen = MENU_SCREEN_HOME;
            }
            break;

        default:
            break;
    }
}

void menu_fsm_on_action_complete(menu_fsm_t *fsm, uint8_t passed, uint8_t error_code) {
    if (!fsm) return;
    fsm->last_error_code = error_code;
    if (passed) {
        fsm->batch_pass++;
        if (fsm->serial_enabled && fsm->action == ACTION_PROGRAM) {
            fsm->next_serial++;
        }
    } else {
        fsm->batch_fail++;
    }
    if (fsm->auto_show_last_report) {
        fsm->evt_load_last_report = 1U;
        fsm->screen = MENU_SCREEN_LAST_REPORT;
    } else {
        fsm->screen = MENU_SCREEN_RESULT;
    }
}

const char *menu_mode_name(prog_mode_t m) {
    switch (m) {
        case MODE_AUTO:       return "Auto";
        case MODE_SWD:        return "SWD";
        case MODE_JTAG:       return "JTAG";
        case MODE_UPDI:       return "UPDI";
        case MODE_UPDI_HV12:  return "UPDI+12V";
        case MODE_SPI_FLASH:  return "SPI Flash";
        case MODE_AVR_ISP:    return "AVR ISP";
        case MODE_I2C_EEPROM: return "I2C EEPROM";
        default:              return "?";
    }
}

const char *menu_action_name(prog_action_t a) {
    switch (a) {
        case ACTION_PROGRAM:     return "Program";
        case ACTION_ERASE_CHIP:  return "Erase Chip";
        case ACTION_VERIFY_ONLY: return "Verify Only";
        case ACTION_TARGET_INFO: return "Target Info";
        default:                 return "?";
    }
}

const char *menu_dut_power_name(dut_power_preset_t p) {
    switch (p) {
        case DUT_PWR_OFF: return "OFF (Ext)";
        case DUT_PWR_1V8: return "1.8V (DNP)";
        case DUT_PWR_3V3: return "3.3V (DNP)";
        case DUT_PWR_5V0: return "5.0V (DNP)";
        default:          return "OFF (Ext)";
    }
}

uint32_t menu_dut_power_mv(dut_power_preset_t p) {
    switch (p) {
        case DUT_PWR_1V8: return 1800UL;
        case DUT_PWR_3V3: return 3300UL;
        case DUT_PWR_5V0: return 5000UL;
        case DUT_PWR_OFF:
        default:          return 0UL;
    }
}

const char *menu_home_item_name(home_menu_item_t item) {
    switch (item) {
        case HOME_ITEM_SOURCE:      return "Source";
        case HOME_ITEM_MODE:        return "Mode";
        case HOME_ITEM_ACTION:      return "Action";
        case HOME_ITEM_DUT_POWER:   return "DUT Power";
        case HOME_ITEM_SERIAL:      return "Serial #";
        case HOME_ITEM_BATCH:       return "Batch/AutoShow";
        case HOME_ITEM_LAST_REPORT: return "Last Report";
        case HOME_ITEM_MSC_MODE:    return "Enter MSC Mode";
        case HOME_ITEM_SELF_TEST:   return "Self-Test";
        default:                    return "";
    }
}
