#pragma once

#include <stdint.h>

#define PROG_HOLD_DURATION_MS 2000UL

typedef enum {
    MENU_SCREEN_HOME = 0,
    MENU_SCREEN_SELECT_SOURCE,
    MENU_SCREEN_SELECT_MODE,
    MENU_SCREEN_SELECT_ACTION,
    MENU_SCREEN_DUT_POWER,
    MENU_SCREEN_SERIAL_CFG,
    MENU_SCREEN_BATCH_PROD,
    MENU_SCREEN_LAST_REPORT,
    MENU_SCREEN_MSC_ACTIVE,
    MENU_SCREEN_HOLD_ARMING,
    MENU_SCREEN_EXECUTING,
    MENU_SCREEN_RESULT,
} menu_screen_t;

typedef enum {
    MODE_AUTO = 0,
    MODE_SWD,
    MODE_JTAG,
    MODE_UPDI,
    MODE_UPDI_HV12,
    MODE_SPI_FLASH,
    MODE_AVR_ISP,
    MODE_I2C_EEPROM,
    MODE_COUNT
} prog_mode_t;

typedef enum {
    ACTION_PROGRAM = 0,
    ACTION_ERASE_CHIP,
    ACTION_VERIFY_ONLY,
    ACTION_TARGET_INFO,
    ACTION_COUNT
} prog_action_t;

typedef enum {
    DUT_PWR_OFF = 0,
    DUT_PWR_1V8,
    DUT_PWR_3V3,
    DUT_PWR_5V0,
    DUT_PWR_COUNT
} dut_power_preset_t;

typedef enum {
    HOME_ITEM_SOURCE = 0,
    HOME_ITEM_MODE,
    HOME_ITEM_ACTION,
    HOME_ITEM_DUT_POWER,
    HOME_ITEM_SERIAL,
    HOME_ITEM_BATCH,
    HOME_ITEM_LAST_REPORT,
    HOME_ITEM_MSC_MODE,
    HOME_ITEM_SELF_TEST,
    HOME_ITEM_COUNT
} home_menu_item_t;

typedef struct {
    menu_screen_t screen;
    uint8_t       cursor;
    prog_mode_t        mode;
    prog_action_t      action;
    dut_power_preset_t dut_power; /* Always defaults to DUT_PWR_OFF (0 mV) on boot */

    uint8_t       serial_enabled;
    uint32_t      next_serial;
    uint8_t       rdp_lock_enabled;
    uint8_t       auto_show_last_report;
    uint8_t       continuous_auto_next;

    uint32_t      batch_pass;
    uint32_t      batch_fail;
    uint8_t       last_error_code;

    /* Dedicated PROG button 2.0 s hold tracking */
    uint8_t       prog_holding;
    uint32_t      prog_hold_start_ms;
    uint8_t       prog_hold_pct; /* 0..100 for OLED progress bar */

    /* One-shot event flags consumed by main loop */
    uint8_t       evt_trigger_action;
    uint8_t       evt_enter_msc;
    uint8_t       evt_exit_msc;
    uint8_t       evt_run_self_test;
    uint8_t       evt_load_last_report;
} menu_fsm_t;

void menu_fsm_init(menu_fsm_t *fsm);

/* Feed EC11 rotation (select-only), EC11 push click (select-only),
 * and dedicated PROG button state (2s hold to trigger). */
void menu_fsm_tick(menu_fsm_t *fsm,
                   int16_t enc_delta,
                   uint8_t enc_click,
                   uint8_t prog_btn_down,
                   uint32_t now_ms);

/* Call when an action finishes to update batch yield, serial counter, and screen */
void menu_fsm_on_action_complete(menu_fsm_t *fsm, uint8_t passed, uint8_t error_code);

const char *menu_mode_name(prog_mode_t m);
const char *menu_action_name(prog_action_t a);
const char *menu_dut_power_name(dut_power_preset_t p);
uint32_t    menu_dut_power_mv(dut_power_preset_t p);
const char *menu_home_item_name(home_menu_item_t item);
