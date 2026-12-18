/**
 * @file boot_status.c
 * @brief User-application helper routines for RTC->BKP0R and 24LC16B blocks 1..7.
 */

#include "boot_status.h"
#include "i2c_eeprom.h"
#include "stm32f407_regs.h"

uint32_t check_bootloader_status(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_DBP;
    RCC->BDCR |= RCC_BDCR_RTCEN;

    uint32_t last_status = RTC->BKP0R;
    RTC->BKP0R = BOOT_OK;
    return last_status;
}

bool app_acknowledge_successful_boot(void)
{
    BootState_t st;
    if (!eeprom_read_boot_state(&st)) {
        return false;
    }
    if (st.state == BOOT_STATE_PENDING) {
        return eeprom_write_boot_state(BOOT_STATE_DONE,
                                       st.fw_major, st.fw_minor, st.fw_patch);
    }
    return true;
}

bool app_write_config_block(uint8_t block_idx, uint8_t offset,
                            const uint8_t *data, uint16_t len)
{
    if ((block_idx < 1U) || (block_idx > 7U) || (data == 0)) {
        return false;
    }
    uint8_t dev_addr = (uint8_t)(BOOT_EEPROM_BLOCK0_ADDR + block_idx);

    while (len > 0U) {
        uint8_t bytes_in_page = (uint8_t)(BOOT_EEPROM_PAGE_SIZE - (offset % BOOT_EEPROM_PAGE_SIZE));
        uint8_t chunk = (len > bytes_in_page) ? bytes_in_page : (uint8_t)len;

        if (!eeprom_write_page_ack_poll(dev_addr, offset, data, chunk)) {
            return false;
        }
        offset = (uint8_t)(offset + chunk);
        data  += chunk;
        len   -= chunk;
    }
    return true;
}

bool app_read_config_block(uint8_t block_idx, uint8_t offset,
                           uint8_t *data_out, uint16_t len)
{
    if ((block_idx < 1U) || (block_idx > 7U) || (data_out == 0) || (len == 0U)) {
        return false;
    }
    uint8_t dev_addr = (uint8_t)(BOOT_EEPROM_BLOCK0_ADDR + block_idx);
    return eeprom_read_bytes(dev_addr, offset, data_out, len);
}
