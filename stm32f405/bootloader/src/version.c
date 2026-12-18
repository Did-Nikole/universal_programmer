/**
 * @file version.c
 * @brief Application header placed at fixed address 0x08010200 (.app_header).
 */

#include "boot_state.h"

#ifndef APP_VERSION_HEX
#define APP_VERSION_HEX 0x00010000UL /* v1.0.0 */
#endif

/** @brief Fixed-location application metadata read by bootloader on fresh EEPROM. */
__attribute__((section(".app_header"), used))
const AppHeader_t g_app_header = {
    .magic    = APP_HEADER_MAGIC,
    .version  = APP_VERSION_HEX,
    .reserved = { 0xFFFFFFFFUL, 0xFFFFFFFFUL }
};
