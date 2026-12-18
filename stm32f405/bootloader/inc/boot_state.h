/**
 * @file boot_state.h
 * @brief Shared bootloader/application ABI: EEPROM BootState_t, firmware.upd
 *        trailer, AppHeader_t at 0x08010200, and RTC->BKP0R diagnostic codes.
 */

#ifndef BOOT_STATE_H
#define BOOT_STATE_H

#include <stdint.h>

/** @brief Main user application base address (Flash Sector 4). */
#define APPLICATION_ADDRESS      0x08010000UL
/** @brief Application version header offset inside Sector 4. */
#define APP_HEADER_ADDRESS       0x08010200UL

/** @brief Maximum user application size on 1024 KB STM32F405RG/F407VG/F429VG (Sectors 4..11 = 960 KB). */
#define APPLICATION_MAX_SIZE     0x000F0000UL
/** @brief Last physical application Flash sector index on 1024 KB die. */
#define APP_LAST_SECTOR          11UL

#if defined(TARGET_F429VG) || defined(TARGET_F429ZGT6)
/** @brief Expected DBGMCU DEV_ID in firmware.upd trailer (STM32F42x/F43x). */
#define EXPECTED_CHIP_ID         0x00000419UL
#else
/** @brief Expected DBGMCU DEV_ID in firmware.upd trailer (STM32F405/F407). */
#define EXPECTED_CHIP_ID         0x00000413UL
#endif
/** @brief Fixed magic byte for BootState_t in 24LC16B Block 0 Page 0. */
#define BOOT_STATE_MAGIC         0xA5U
/** @brief Fixed magic word for AppHeader_t ('ADUP'). */
#define APP_HEADER_MAGIC         0x50554441UL

/** @brief 7-bit I2C base address of Microchip 24LC16BT-I/OT Block 0. */
#define BOOT_EEPROM_BLOCK0_ADDR  0x50U
/** @brief 24LC16B physical page write size in bytes. */
#define BOOT_EEPROM_PAGE_SIZE    16U

/** @brief Diagnostic status codes written to RTC->BKP0R. */
typedef uint32_t BootDiagCode_t;
#define BOOT_OK             0x00000000UL /**< Normal boot / no card inserted */
#define ERR_SD_MOUNT        0xDEAD0001UL /**< SD init or FAT mount failed (silent) */
#define ERR_FILE_IO         0xDEAD0002UL /**< firmware.upd invalid size or I/O error */
#define ERR_CHIP_ID         0xDEAD0003UL /**< Trailer chip_id != EXPECTED_CHIP_ID */
#define ERR_CRC_FAIL        0xDEAD0004UL /**< Hardware CRC32 mismatch */
#define ERR_FLASH_ERASE     0xDEAD0005UL /**< Fatal: Flash sector erase failed (5 blinks) */
#define ERR_FLASH_WRITE     0xDEAD0006UL /**< Fatal: Flash program/verify mismatch (6 blinks) */
#define ERR_EEPROM_IO       0xDEAD0007UL /**< Fatal: 24LC16B I2C/ACK failure (7 blinks) */
#define ERR_CORRUPT_APP     0xDEAD0008UL /**< Fatal: Invalid app SP at 0x08010000 (8 blinks) */
#define ERR_RECOVERING      0xDEAD0009UL /**< Brownout recovery triggered */

/** @brief Persistent bootloader state values stored in EEPROM Page 0. */
typedef enum {
    BOOT_STATE_DONE        = 0x00U, /**< Stable; normal application execution */
    BOOT_STATE_IN_PROGRESS = 0x01U, /**< Flash erase/write in-flight */
    BOOT_STATE_PENDING     = 0x02U  /**< Newly flashed; awaiting app self-test ACK */
} BootStateEnum_t;

/** @brief 16-byte atomic EEPROM record stored at Block 0 (0x50), offset 0x00. */
typedef struct __attribute__((packed)) {
    uint8_t magic;         /**< Must equal BOOT_STATE_MAGIC (0xA5) */
    uint8_t state;         /**< BootStateEnum_t */
    uint8_t fw_major;      /**< Active firmware major version */
    uint8_t fw_minor;      /**< Active firmware minor version */
    uint8_t fw_patch;      /**< Active firmware patch version */
    uint8_t crc8;          /**< CRC-8 (poly 0x07) over bytes 0..4 */
    uint8_t reserved[10];  /**< Padded with 0xFF to 16-byte page boundary */
} BootState_t;

/** @brief 12-byte trailer appended to the end of firmware.upd. */
typedef struct __attribute__((packed)) {
    uint32_t chip_id;      /**< Must equal EXPECTED_CHIP_ID (0x00000413) */
    uint32_t version;      /**< Packed (major << 16) | (minor << 8) | patch */
    uint32_t crc32;        /**< STM32 hardware CRC32 over payload body */
} UpdateTrailer_t;

/** @brief 16-byte application header located at 0x08010200 (.app_header). */
typedef struct __attribute__((packed)) {
    uint32_t magic;        /**< APP_HEADER_MAGIC ('ADUP') */
    uint32_t version;      /**< Packed (major << 16) | (minor << 8) | patch */
    uint32_t reserved[2];  /**< Reserved (0xFFFFFFFF) */
} AppHeader_t;

/** @brief Pack (major, minor, patch) into a 24-bit comparable version integer. */
static inline uint32_t boot_pack_version(uint8_t major, uint8_t minor, uint8_t patch) {
    return ((uint32_t)major << 16U) | ((uint32_t)minor << 8U) | (uint32_t)patch;
}

#endif /* BOOT_STATE_H */
