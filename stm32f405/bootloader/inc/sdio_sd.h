/**
 * @file sdio_sd.h
 * @brief Bare-metal 4-bit SDIO + DMA2 Stream 3 driver with PG15 Card Detect.
 */

#ifndef SDIO_SD_H
#define SDIO_SD_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Fixed SD block size in bytes. */
#define SD_BLOCK_SIZE 512U

/**
 * @brief Configure PG15 mechanical Card-Detect input (active low, internal pull-up).
 */
void sd_cd_init(void);

/**
 * @brief Return PG15 to default reset state prior to jumping to application.
 */
void sd_cd_deinit(void);

/**
 * @brief Sample mechanical Card-Detect switch on PG15.
 * @return true if a microSD card is physically seated (PG15 == LOW).
 */
bool sd_is_card_inserted(void);

/**
 * @brief Initialize SDIO peripheral, DMA2 Stream 3, identify card, and enter 4-bit mode.
 * @return true on successful card initialization, false on timeout or protocol error.
 */
bool sd_init(void);

/**
 * @brief Reset and disable SDIO, DMA2 Stream 3, and PC8..PC12/PD2 GPIOs.
 */
void sd_deinit(void);

/**
 * @brief Read one or more 512-byte blocks using SDIO + DMA2 Stream 3.
 * @param lba   Logical block address (512-byte sector index).
 * @param count Number of consecutive 512-byte blocks to read.
 * @param buf   32-bit aligned destination buffer (count * 512 bytes).
 * @return true on success, false on CRC/timeout/DMA error.
 */
bool sd_read_blocks(uint32_t lba, uint32_t count, uint8_t *buf);

/**
 * @brief Write a single 512-byte block (used for optional FIRMWARE.UPD -> .BAK rename).
 * @param lba Logical block address (512-byte sector index).
 * @param buf 32-bit aligned 512-byte source buffer.
 * @return true on success, false on CRC/timeout error.
 */
bool sd_write_block(uint32_t lba, const uint8_t *buf);

#endif /* SDIO_SD_H */
