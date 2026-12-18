/**
 * @file flash_ops.h
 * @brief Hardware CRC32, SRAM vector relocation, and Sectors 4..11 Flash ops.
 */

#ifndef FLASH_OPS_H
#define FLASH_OPS_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Enable and reset the STM32F407 hardware CRC32 peripheral. */
void hw_crc_init(void);

/** @brief Disable hardware CRC32 clock prior to application jump. */
void hw_crc_deinit(void);

/** @brief Reset hardware CRC32 accumulator to 0xFFFFFFFF. */
void hw_crc_reset(void);

/**
 * @brief Feed 32-bit words into the hardware CRC32 engine (pads tail with 0xFF).
 * @param data Pointer to byte buffer.
 * @param len  Number of bytes in chunk.
 */
void hw_crc_update(const uint8_t *data, uint32_t len);

/** @brief Return the current hardware CRC32 register value. */
uint32_t hw_crc_value(void);

/**
 * @brief Copy the Flash vector table to SRAM and switch SCB->VTOR so TIM6 LED
 *        interrupts execute without stalling during single-bank Flash operations.
 */
void vectors_relocate_to_ram(void);

/** @brief Restore SCB->VTOR back to bootloader Flash base (0x08000000). */
void vectors_restore_to_flash(void);

/** @brief Unlock internal Flash CR for erase/program operations. */
void flash_unlock(void);

/** @brief Re-lock internal Flash CR and flush instruction/data caches. */
void flash_lock(void);

/**
 * @brief Erase application Flash Sectors 4 through 11 (0x08010000..0x080FFFFF).
 * @return true if all 8 sectors erased cleanly with no Flash error flags.
 */
bool flash_erase_app_sectors(void);

/**
 * @brief Program a 32-bit aligned buffer into internal Flash (32-bit parallelism).
 * @param dst_addr Target Flash address (word-aligned, >= 0x08010000).
 * @param src      Source byte buffer.
 * @param len      Number of bytes (tail < 4 bytes padded with 0xFF).
 * @return true if all words programmed and verified without error.
 */
bool flash_program_buffer(uint32_t dst_addr, const uint8_t *src, uint32_t len);

#endif /* FLASH_OPS_H */
