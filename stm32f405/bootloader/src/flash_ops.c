/**
 * @file flash_ops.c
 * @brief Hardware CRC32, SRAM vector table relocation, and internal Flash Sectors 4..11 ops.
 */

#include "flash_ops.h"
#include "boot_state.h"
#include "stm32f407_regs.h"

/** @brief 512-byte aligned SRAM vector table used during Flash erase/program. */
static uint32_t g_ram_vector_table[128] __attribute__((aligned(512)));

void hw_crc_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN;
    (void)RCC->AHB1ENR;
    CRC->CR = CRC_CR_RESET;
}

void hw_crc_deinit(void)
{
    RCC->AHB1ENR &= ~RCC_AHB1ENR_CRCEN;
}

void hw_crc_reset(void)
{
    CRC->CR = CRC_CR_RESET;
}

void hw_crc_update(const uint8_t *data, uint32_t len)
{
    uint32_t i = 0UL;
    while ((i + 4UL) <= len) {
        uint32_t w = (uint32_t)data[i] |
                     ((uint32_t)data[i + 1UL] << 8U) |
                     ((uint32_t)data[i + 2UL] << 16U) |
                     ((uint32_t)data[i + 3UL] << 24U);
        CRC->DR = w;
        i += 4UL;
    }
    if (i < len) {
        uint32_t w = 0xFFFFFFFFUL;
        uint32_t rem = len - i;
        if (rem >= 1UL) w = (w & ~0x000000FFUL) | (uint32_t)data[i];
        if (rem >= 2UL) w = (w & ~0x0000FF00UL) | ((uint32_t)data[i + 1UL] << 8U);
        if (rem >= 3UL) w = (w & ~0x00FF0000UL) | ((uint32_t)data[i + 2UL] << 16U);
        CRC->DR = w;
    }
}

uint32_t hw_crc_value(void)
{
    return CRC->DR;
}

void vectors_relocate_to_ram(void)
{
    const uint32_t *flash_vectors = (const uint32_t *)0x08000000UL;
    for (uint32_t i = 0UL; i < 98UL; i++) {
        g_ram_vector_table[i] = flash_vectors[i];
    }
    cpu_disable_irq();
    SCB->VTOR = ((uint32_t)g_ram_vector_table) & SCB_VTOR_TBLOFF_Msk;
    cpu_dsb();
    cpu_isb();
    cpu_enable_irq();
}

void vectors_restore_to_flash(void)
{
    cpu_disable_irq();
    SCB->VTOR = 0x08000000UL;
    cpu_dsb();
    cpu_isb();
    cpu_enable_irq();
}

static bool flash_wait_not_busy(void)
{
    while ((FLASH->SR & FLASH_SR_BSY) != 0UL) {
        __asm__ volatile("nop");
    }
    if ((FLASH->SR & FLASH_SR_ERR_MASK) != 0UL) {
        FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;
        return false;
    }
    return true;
}

void flash_unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0UL) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
}

void flash_lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
    /* Reset and re-enable I/D caches so subsequent Flash reads see fresh data. */
    FLASH->ACR &= ~(FLASH_ACR_ICEN | FLASH_ACR_DCEN);
    FLASH->ACR |= (FLASH_ACR_ICRST | FLASH_ACR_DCRST);
    FLASH->ACR &= ~(FLASH_ACR_ICRST | FLASH_ACR_DCRST);
    FLASH->ACR |= (FLASH_ACR_ICEN | FLASH_ACR_DCEN);
}

bool flash_erase_app_sectors(void)
{
    FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;

    /* Clamp last sector to physical Flash size register (0x1FFF7A22) for safety. */
    uint16_t flash_kb = *(__IO uint16_t *)0x1FFF7A22UL;
    uint32_t max_sector = (flash_kb >= 1024U) ? 11UL : 7UL;
    uint32_t last_sector = (APP_LAST_SECTOR < max_sector) ? APP_LAST_SECTOR : max_sector;

    /* Erase application sectors: 4..7 (512 KB F407ZET6) or 4..11 (1024 KB F429ZGT6). */
    for (uint32_t sector = 4UL; sector <= last_sector; sector++) {
        if (!flash_wait_not_busy()) {
            return false;
        }
        FLASH->CR = FLASH_CR_PSIZE_X32 | FLASH_CR_SER | (sector << FLASH_CR_SNB_SHIFT);
        FLASH->CR |= FLASH_CR_STRT;
        cpu_dsb();
        if (!flash_wait_not_busy()) {
            FLASH->CR &= ~FLASH_CR_SER;
            return false;
        }
        FLASH->CR &= ~FLASH_CR_SER;
    }
    return true;
}

bool flash_program_buffer(uint32_t dst_addr, const uint8_t *src, uint32_t len)
{
    if ((dst_addr & 3UL) != 0UL) {
        return false;
    }
    FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;

    uint32_t i = 0UL;
    while (i < len) {
        uint32_t word = 0xFFFFFFFFUL;
        uint32_t rem = len - i;
        if (rem >= 4UL) {
            word = (uint32_t)src[i] |
                   ((uint32_t)src[i + 1UL] << 8U) |
                   ((uint32_t)src[i + 2UL] << 16U) |
                   ((uint32_t)src[i + 3UL] << 24U);
        } else {
            if (rem >= 1UL) word = (word & ~0x000000FFUL) | (uint32_t)src[i];
            if (rem >= 2UL) word = (word & ~0x0000FF00UL) | ((uint32_t)src[i + 1UL] << 8U);
            if (rem >= 3UL) word = (word & ~0x00FF0000UL) | ((uint32_t)src[i + 2UL] << 16U);
        }

        if (!flash_wait_not_busy()) {
            return false;
        }
        FLASH->CR = FLASH_CR_PSIZE_X32 | FLASH_CR_PG;
        *(__IO uint32_t *)(dst_addr + i) = word;
        cpu_dsb();
        if (!flash_wait_not_busy()) {
            FLASH->CR &= ~FLASH_CR_PG;
            return false;
        }
        FLASH->CR &= ~FLASH_CR_PG;

        /* Immediate word readback verification. */
        if (*(__IO uint32_t *)(dst_addr + i) != word) {
            return false;
        }
        i += 4UL;
    }
    return true;
}
