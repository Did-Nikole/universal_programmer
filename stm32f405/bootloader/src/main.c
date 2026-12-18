/**
 * @file main.c
 * @brief STM32F407ZET6 SD-Card Auto-Updater (firmware.upd) Bootloader for stm32_som_v3.3.
 *
 * Implements the v3.3 bootloader pipeline:
 *   1. 16 MHz HSE -> 168 MHz SYSCLK / 48 MHz SDIO PLL + SysTick.
 *   2. PB2 Status LED (TIM6 150 ms .RamFunc ISR), PG15 CD, CRC32, I2C1 (PB6/PB7).
 *   3. 24LC16BT-I/OT EEPROM BootState_t validation & baseline version capture.
 *   4. Instant bypass to app when PG15 == HIGH (no card seated).
 *   5. 4-bit SDIO DMA mount, FIRMWARE.UPD trailer & hardware CRC32 verification.
 *   6. Version gating (relaxed to >= on BOOT_STATE_IN_PROGRESS brownout recovery).
 *   7. Atomic Flash Sectors 4..11 erase/program/verify with SRAM VTOR relocation.
 *   8. Full peripheral teardown and jump to main application at 0x08010000.
 */

#include <stdbool.h>
#include <stdint.h>

#include "board_v33.h"
#include "boot_state.h"
#include "clock.h"
#include "fat32_ro.h"
#include "flash_ops.h"
#include "i2c_eeprom.h"
#include "led_tim6.h"
#include "sdio_sd.h"

/** @brief 4 KB 32-bit aligned streaming buffer for SDIO DMA and Flash writes. */
#define WORK_BUFFER_SIZE 4096UL

static uint8_t g_work_buf[WORK_BUFFER_SIZE] __attribute__((aligned(4)));
static bool    g_sd_initialized = false;

static void log_diag_code(uint32_t err_code)
{
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_DBP;
    RCC->BDCR |= RCC_BDCR_RTCEN;
    RTC->BKP0R = err_code;
}

static void system_panic(uint32_t err_code)
{
    log_diag_code(err_code);
    led_set_panic_code((uint8_t)(err_code & 0xFFUL));
    while (1) {
        cpu_wfi();
    }
}

static bool app_vector_is_valid(void)
{
    uint32_t app_sp = *(__IO uint32_t *)APPLICATION_ADDRESS;
    return ((app_sp & 0x2FFE0000UL) == 0x20000000UL);
}

static void jump_to_application(void)
{
    uint32_t app_sp = *(__IO uint32_t *)APPLICATION_ADDRESS;
    if ((app_sp & 0x2FFE0000UL) != 0x20000000UL) {
        system_panic(ERR_CORRUPT_APP);
    }

    /* Full manual peripheral teardown prior to application handover. */
    led_tim6_deinit();
    sd_cd_deinit();
    eeprom_i2c_deinit();
    if (g_sd_initialized) {
        sd_deinit();
        g_sd_initialized = false;
    }
    hw_crc_deinit();

    SysTick->CTRL = 0UL;
    SysTick->LOAD = 0UL;
    SysTick->VAL  = 0UL;

    cpu_disable_irq();
    for (uint8_t i = 0U; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    system_clock_deinit_to_hsi();

    SCB->VTOR = APPLICATION_ADDRESS;
    cpu_dsb();
    cpu_isb();
    cpu_set_msp(app_sp);

    uint32_t app_entry = *(__IO uint32_t *)(APPLICATION_ADDRESS + 4UL);
    void (*app_reset_handler)(void) = (void (*)(void))app_entry;
    cpu_enable_irq();
    app_reset_handler();

    while (1) {
        cpu_wfi();
    }
}

/** @brief Bootloader entry point. */
int main(void)
{
    system_clock_init_168mhz();
    led_tim6_init();
    sd_cd_init();
    hw_crc_init();
    eeprom_i2c_init();

    /* Step 3: Read and validate persistent BootState_t from 24LC16B (0x50:0x00). */
    BootState_t current_state;
    bool state_valid = eeprom_read_boot_state(&current_state);
    if (!state_valid) {
        current_state.magic    = BOOT_STATE_MAGIC;
        current_state.state    = BOOT_STATE_DONE;
        current_state.fw_major = 0U;
        current_state.fw_minor = 0U;
        current_state.fw_patch = 0U;

        /* If a valid application already exists in Flash, seed baseline version from .app_header. */
        if (app_vector_is_valid()) {
            const AppHeader_t *hdr = (const AppHeader_t *)APP_HEADER_ADDRESS;
            if (hdr->magic == APP_HEADER_MAGIC) {
                current_state.fw_major = (uint8_t)((hdr->version >> 16U) & 0xFFUL);
                current_state.fw_minor = (uint8_t)((hdr->version >> 8U)  & 0xFFUL);
                current_state.fw_patch = (uint8_t)(hdr->version & 0xFFUL);
            }
        }
        (void)eeprom_write_boot_state(BOOT_STATE_DONE,
                                      current_state.fw_major,
                                      current_state.fw_minor,
                                      current_state.fw_patch);
    } else if (current_state.state == BOOT_STATE_IN_PROGRESS) {
        log_diag_code(ERR_RECOVERING);
        led_set_state(LED_STATE_RECOVERING);
    }

    /* Step 4: Mechanical Card Detect on PG15 (HIGH = no card -> instant bypass). */
    if (!sd_is_card_inserted()) {
        log_diag_code(BOOT_OK);
        jump_to_application();
    }

    if (!sd_init()) {
        g_sd_initialized = true;
        log_diag_code(ERR_SD_MOUNT);
        jump_to_application();
    }
    g_sd_initialized = true;

    FatVolume_t vol;
    if (!fat_mount(&vol)) {
        log_diag_code(ERR_SD_MOUNT);
        jump_to_application();
    }

    FatFile_t upd_file;
    if (!fat_open_root_file(&vol, "FIRMWAREUPD", &upd_file)) {
        log_diag_code(BOOT_OK);
        jump_to_application();
    }

    /* Step 5: Trailer & Hardware CRC32 verification. */
    if ((upd_file.file_size <= (sizeof(UpdateTrailer_t) + 512UL)) ||
        ((upd_file.file_size - sizeof(UpdateTrailer_t)) > APPLICATION_MAX_SIZE)) {
        log_diag_code(ERR_FILE_IO);
        jump_to_application();
    }

    uint32_t payload_size = upd_file.file_size - (uint32_t)sizeof(UpdateTrailer_t);
    UpdateTrailer_t trailer;
    uint32_t br = 0UL;

    if (!fat_seek(&upd_file, payload_size) ||
        !fat_read(&upd_file, (uint8_t *)&trailer, sizeof(UpdateTrailer_t), &br) ||
        (br != sizeof(UpdateTrailer_t))) {
        log_diag_code(ERR_FILE_IO);
        jump_to_application();
    }

    if (trailer.chip_id != EXPECTED_CHIP_ID) {
        log_diag_code(ERR_CHIP_ID);
        jump_to_application();
    }

    /* Stream payload body through hardware CRC32 engine. */
    if (!fat_seek(&upd_file, 0UL)) {
        log_diag_code(ERR_FILE_IO);
        jump_to_application();
    }
    hw_crc_reset();
    uint32_t remaining = payload_size;
    while (remaining > 0UL) {
        uint32_t chunk = (remaining > WORK_BUFFER_SIZE) ? WORK_BUFFER_SIZE : remaining;
        if (!fat_read(&upd_file, g_work_buf, chunk, &br) || (br != chunk)) {
            log_diag_code(ERR_FILE_IO);
            jump_to_application();
        }
        hw_crc_update(g_work_buf, chunk);
        remaining -= chunk;
    }

    if (hw_crc_value() != trailer.crc32) {
        log_diag_code(ERR_CRC_FAIL);
        jump_to_application();
    }

    /* Version gating (relaxed to >= during brownout recovery). */
    uint8_t req_major = (uint8_t)((trailer.version >> 16U) & 0xFFUL);
    uint8_t req_minor = (uint8_t)((trailer.version >> 8U)  & 0xFFUL);
    uint8_t req_patch = (uint8_t)(trailer.version & 0xFFUL);
    uint32_t current_v = boot_pack_version(current_state.fw_major,
                                           current_state.fw_minor,
                                           current_state.fw_patch);

    bool update_allowed = false;
    if (current_state.state == BOOT_STATE_IN_PROGRESS) {
        update_allowed = (trailer.version >= current_v);
    } else {
        update_allowed = (trailer.version > current_v);
    }

    if (!update_allowed) {
        log_diag_code(BOOT_OK);
        jump_to_application();
    }

    /* Step 6: Execute Flash Update Pipeline. */
    if (current_state.state != BOOT_STATE_IN_PROGRESS) {
        led_set_state(LED_STATE_PROGRAMMING);
    }
    if (!eeprom_write_boot_state(BOOT_STATE_IN_PROGRESS, req_major, req_minor, req_patch)) {
        system_panic(ERR_EEPROM_IO);
    }

    vectors_relocate_to_ram();
    flash_unlock();

    if (!flash_erase_app_sectors()) {
        flash_lock();
        vectors_restore_to_flash();
        system_panic(ERR_FLASH_ERASE);
    }

    bool flash_ok = fat_seek(&upd_file, 0UL);
    uint32_t flash_addr = APPLICATION_ADDRESS;
    remaining = payload_size;

    while (flash_ok && (remaining > 0UL)) {
        uint32_t chunk = (remaining > WORK_BUFFER_SIZE) ? WORK_BUFFER_SIZE : remaining;
        if (!fat_read(&upd_file, g_work_buf, chunk, &br) || (br != chunk)) {
            flash_ok = false;
            break;
        }
        if (!flash_program_buffer(flash_addr, g_work_buf, chunk)) {
            flash_ok = false;
            break;
        }
        flash_addr += chunk;
        remaining  -= chunk;
    }

    flash_lock();
    vectors_restore_to_flash();

    if (!flash_ok) {
        system_panic(ERR_FLASH_WRITE);
    }

    /* End-to-end hardware CRC32 readback verification of programmed internal Flash. */
    hw_crc_reset();
    hw_crc_update((const uint8_t *)APPLICATION_ADDRESS, payload_size);
    if (hw_crc_value() != trailer.crc32) {
        system_panic(ERR_FLASH_WRITE);
    }

    if (!eeprom_write_boot_state(BOOT_STATE_DONE, req_major, req_minor, req_patch)) {
        system_panic(ERR_EEPROM_IO);
    }

    /* Rename FIRMWARE.UPD -> FIRMWARE.BAK on SD card so next boot is immediate. */
    (void)fat_rename_root_file(&upd_file, "FIRMWAREBAK");

    led_set_state(LED_STATE_OFF);
    log_diag_code(BOOT_OK);
    jump_to_application();
    return 0;
}
