/**
 * @file i2c_eeprom.h
 * @brief Bare-metal I2C1 (PB6/PB7, 400 kHz) driver for Microchip 24LC16BT-I/OT.
 */

#ifndef I2C_EEPROM_H
#define I2C_EEPROM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "boot_state.h"

/**
 * @brief Initialize I2C1 on PB6 (SCL) and PB7 (SDA) at 400 kHz Fast-Mode.
 */
void eeprom_i2c_init(void);

/**
 * @brief Reset and disable I2C1 and return PB6/PB7 to analog/reset state.
 */
void eeprom_i2c_deinit(void);

/**
 * @brief Compute SMBus CRC-8 (polynomial 0x07, init 0x00).
 * @param data Input byte buffer.
 * @param len  Number of bytes.
 * @return Computed 8-bit CRC.
 */
uint8_t eeprom_crc8(const uint8_t *data, size_t len);

/**
 * @brief Read bytes from a 24LC16B block (0x50..0x57).
 * @param block_addr 7-bit I2C block address (0x50..0x57).
 * @param mem_offset Starting byte offset within the 256-byte block.
 * @param buf        Destination buffer.
 * @param len        Number of bytes to read.
 * @return true on success, false on bus error or timeout.
 */
bool eeprom_read_bytes(uint8_t block_addr, uint8_t mem_offset, uint8_t *buf, size_t len);

/**
 * @brief Write up to 16 bytes within a single 24LC16B page and ACK-poll completion.
 * @param block_addr 7-bit I2C block address (0x50..0x57).
 * @param mem_offset Starting byte offset (must not cross 16-byte page boundary).
 * @param data       Source buffer.
 * @param len        Number of bytes (1..16).
 * @return true on success, false on bus error or ACK-poll timeout.
 */
bool eeprom_write_page_ack_poll(uint8_t block_addr, uint8_t mem_offset,
                                const uint8_t *data, size_t len);

/**
 * @brief Read and validate BootState_t from Block 0 (0x50), offset 0x00.
 * @param state_out Output structure populated on success.
 * @return true if I2C read succeeded and both magic (0xA5) and CRC-8 match.
 */
bool eeprom_read_boot_state(BootState_t *state_out);

/**
 * @brief Atomically commit a new BootState_t to Block 0 Page 0 with ACK polling.
 * @param state Operating state enum.
 * @param major Firmware major version.
 * @param minor Firmware minor version.
 * @param patch Firmware patch version.
 * @return true if write and internal write-cycle ACK poll succeeded.
 */
bool eeprom_write_boot_state(BootStateEnum_t state,
                             uint8_t major, uint8_t minor, uint8_t patch);

#endif /* I2C_EEPROM_H */
