/**
 * @file boot_status.h
 * @brief User-application helper API for bootloader diagnostics and EEPROM blocks 1..7.
 */

#ifndef BOOT_STATUS_H
#define BOOT_STATUS_H

#include <stdbool.h>
#include <stdint.h>
#include "boot_state.h"

/**
 * @brief Read and clear the bootloader diagnostic latch in RTC->BKP0R.
 * @return BootDiagCode_t value logged by the bootloader.
 */
uint32_t check_bootloader_status(void);

/**
 * @brief Transition EEPROM BootState_t from BOOT_STATE_PENDING to BOOT_STATE_DONE.
 * @return true on success (or if state was already BOOT_STATE_DONE).
 */
bool app_acknowledge_successful_boot(void);

/**
 * @brief Write persistent user config data across 16-byte pages in EEPROM blocks 1..7.
 * @param block_idx Block index (1..7, corresponding to 7-bit I2C 0x51..0x57).
 * @param offset    Byte offset within block (0..255).
 * @param data      Source buffer.
 * @param len       Byte count.
 * @return true on success.
 */
bool app_write_config_block(uint8_t block_idx, uint8_t offset,
                            const uint8_t *data, uint16_t len);

/**
 * @brief Read persistent user config data from EEPROM blocks 1..7.
 * @param block_idx Block index (1..7, corresponding to 7-bit I2C 0x51..0x57).
 * @param offset    Byte offset within block (0..255).
 * @param data_out  Destination buffer.
 * @param len       Byte count.
 * @return true on success.
 */
bool app_read_config_block(uint8_t block_idx, uint8_t offset,
                           uint8_t *data_out, uint16_t len);

#endif /* BOOT_STATUS_H */
