/**
 * @file i2c_eeprom.c
 * @brief Bare-metal I2C1 (PB6/PB7, 400 kHz) driver for Microchip 24LC16BT-I/OT.
 */

#include "i2c_eeprom.h"
#include "board_v33.h"
#include "clock.h"

#define I2C_TIMEOUT_MS         100UL
#define EEPROM_MAX_ACK_POLLS   100U

static bool i2c_wait_flag_set(volatile uint32_t *reg, uint32_t mask)
{
    uint32_t start = systick_get_ms();
    while ((*reg & mask) == 0UL) {
        if ((I2C1->SR1 & (I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO)) != 0UL) {
            return false;
        }
        if ((uint32_t)(systick_get_ms() - start) >= I2C_TIMEOUT_MS) {
            return false;
        }
    }
    return true;
}

static bool i2c_wait_busy_clear(void)
{
    uint32_t start = systick_get_ms();
    while ((I2C1->SR2 & I2C_SR2_BUSY) != 0UL) {
        if ((uint32_t)(systick_get_ms() - start) >= I2C_TIMEOUT_MS) {
            return false;
        }
    }
    return true;
}

void eeprom_i2c_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    (void)RCC->APB1ENR;

    /* PB6 (SCL) and PB7 (SDA): Alternate Function 4, Open-Drain, Pull-Up, Very High speed. */
    EEPROM_I2C_PORT->MODER = (EEPROM_I2C_PORT->MODER & ~((3UL << (EEPROM_SCL_PIN * 2U)) |
                                                         (3UL << (EEPROM_SDA_PIN * 2U)))) |
                             (2UL << (EEPROM_SCL_PIN * 2U)) |
                             (2UL << (EEPROM_SDA_PIN * 2U));
    EEPROM_I2C_PORT->OTYPER |= (1UL << EEPROM_SCL_PIN) | (1UL << EEPROM_SDA_PIN);
    EEPROM_I2C_PORT->OSPEEDR |= (3UL << (EEPROM_SCL_PIN * 2U)) | (3UL << (EEPROM_SDA_PIN * 2U));
    EEPROM_I2C_PORT->PUPDR = (EEPROM_I2C_PORT->PUPDR & ~((3UL << (EEPROM_SCL_PIN * 2U)) |
                                                         (3UL << (EEPROM_SDA_PIN * 2U)))) |
                             (1UL << (EEPROM_SCL_PIN * 2U)) |
                             (1UL << (EEPROM_SDA_PIN * 2U));
    EEPROM_I2C_PORT->AFR[0] = (EEPROM_I2C_PORT->AFR[0] & ~((0xFUL << (EEPROM_SCL_PIN * 4U)) |
                                                           (0xFUL << (EEPROM_SDA_PIN * 4U)))) |
                              ((uint32_t)EEPROM_I2C_AF << (EEPROM_SCL_PIN * 4U)) |
                              ((uint32_t)EEPROM_I2C_AF << (EEPROM_SDA_PIN * 4U));

    /* Reset I2C1 peripheral. */
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;

    /* APB1 = 42 MHz; Fast-Mode 400 kHz (Tlow=2*Thigh => CCR = 42 MHz / (3 * 400 kHz) = 35). */
    I2C1->CR2   = 42UL;
    I2C1->CCR   = I2C_CCR_FS | 35UL;
    I2C1->TRISE = 13UL; /* (300 ns / 23.8 ns) + 1 */
    I2C1->CR1   = I2C_CR1_PE;
}

void eeprom_i2c_deinit(void)
{
    I2C1->CR1 = 0UL;
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;
    RCC->APB1ENR  &= ~RCC_APB1ENR_I2C1EN;

    EEPROM_I2C_PORT->MODER &= ~((3UL << (EEPROM_SCL_PIN * 2U)) |
                                (3UL << (EEPROM_SDA_PIN * 2U)));
    EEPROM_I2C_PORT->PUPDR &= ~((3UL << (EEPROM_SCL_PIN * 2U)) |
                                (3UL << (EEPROM_SDA_PIN * 2U)));
}

uint8_t eeprom_crc8(const uint8_t *data, size_t len)
{
    uint8_t crc = 0x00U;
    for (size_t i = 0U; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++) {
            if ((crc & 0x80U) != 0U) {
                crc = (uint8_t)((crc << 1U) ^ 0x07U);
            } else {
                crc <<= 1U;
            }
        }
    }
    return crc;
}

static bool eeprom_ack_poll(uint8_t block_addr)
{
    for (uint16_t attempt = 0U; attempt < EEPROM_MAX_ACK_POLLS; attempt++) {
        if (!i2c_wait_busy_clear()) {
            return false;
        }
        I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
        I2C1->CR1 |= I2C_CR1_START;
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) {
            I2C1->CR1 |= I2C_CR1_STOP;
            return false;
        }
        I2C1->DR = (uint32_t)(block_addr << 1U);
        uint32_t start = systick_get_ms();
        while (1) {
            uint32_t sr1 = I2C1->SR1;
            if ((sr1 & I2C_SR1_ADDR) != 0UL) {
                (void)I2C1->SR1;
                (void)I2C1->SR2;
                I2C1->CR1 |= I2C_CR1_STOP;
                return true;
            }
            if ((sr1 & I2C_SR1_AF) != 0UL) {
                I2C1->SR1 &= ~I2C_SR1_AF;
                I2C1->CR1 |= I2C_CR1_STOP;
                break;
            }
            if ((uint32_t)(systick_get_ms() - start) >= 5UL) {
                I2C1->CR1 |= I2C_CR1_STOP;
                break;
            }
        }
        systick_delay_ms(1UL);
    }
    return false;
}

bool eeprom_read_bytes(uint8_t block_addr, uint8_t mem_offset, uint8_t *buf, size_t len)
{
    if ((buf == 0) || (len == 0U) || !i2c_wait_busy_clear()) {
        return false;
    }

    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);

    /* Phase 1: Write internal memory offset byte. */
    I2C1->CR1 |= I2C_CR1_START;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) goto err;

    I2C1->DR = (uint32_t)(block_addr << 1U);
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_ADDR)) goto err;
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_TXE)) goto err;
    I2C1->DR = mem_offset;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_BTF)) goto err;

    /* Phase 2: Repeated START for sequential read. */
    I2C1->CR1 |= I2C_CR1_ACK | I2C_CR1_START;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) goto err;

    I2C1->DR = (uint32_t)((block_addr << 1U) | 1U);
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_ADDR)) goto err;

    if (len == 1U) {
        I2C1->CR1 &= ~I2C_CR1_ACK;
        (void)I2C1->SR1;
        (void)I2C1->SR2;
        I2C1->CR1 |= I2C_CR1_STOP;
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_RXNE)) goto err;
        buf[0] = (uint8_t)I2C1->DR;
        return true;
    }

    (void)I2C1->SR1;
    (void)I2C1->SR2;

    for (size_t i = 0U; i < len; i++) {
        if (i == (len - 1U)) {
            I2C1->CR1 &= ~I2C_CR1_ACK;
            I2C1->CR1 |= I2C_CR1_STOP;
        }
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_RXNE)) goto err;
        buf[i] = (uint8_t)I2C1->DR;
    }
    return true;

err:
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
    return false;
}

bool eeprom_write_page_ack_poll(uint8_t block_addr, uint8_t mem_offset,
                                const uint8_t *data, size_t len)
{
    if ((data == 0) || (len == 0U) || (len > BOOT_EEPROM_PAGE_SIZE)) {
        return false;
    }
    if (!i2c_wait_busy_clear()) {
        return false;
    }

    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);

    I2C1->CR1 |= I2C_CR1_START;
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_SB)) goto err;

    I2C1->DR = (uint32_t)(block_addr << 1U);
    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_ADDR)) goto err;
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_TXE)) goto err;
    I2C1->DR = mem_offset;

    for (size_t i = 0U; i < len; i++) {
        if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_TXE)) goto err;
        I2C1->DR = data[i];
    }

    if (!i2c_wait_flag_set(&I2C1->SR1, I2C_SR1_BTF)) goto err;
    I2C1->CR1 |= I2C_CR1_STOP;

    return eeprom_ack_poll(block_addr);

err:
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO);
    return false;
}

bool eeprom_read_boot_state(BootState_t *state_out)
{
    if (!eeprom_read_bytes(BOOT_EEPROM_BLOCK0_ADDR, 0x00U,
                           (uint8_t *)state_out, sizeof(BootState_t))) {
        return false;
    }
    if (state_out->magic != BOOT_STATE_MAGIC) {
        return false;
    }
    return (eeprom_crc8((const uint8_t *)state_out, 5U) == state_out->crc8);
}

bool eeprom_write_boot_state(BootStateEnum_t state,
                             uint8_t major, uint8_t minor, uint8_t patch)
{
    BootState_t rec;
    uint8_t *raw = (uint8_t *)&rec;
    for (size_t i = 0U; i < sizeof(rec); i++) {
        raw[i] = 0xFFU;
    }
    rec.magic    = BOOT_STATE_MAGIC;
    rec.state    = (uint8_t)state;
    rec.fw_major = major;
    rec.fw_minor = minor;
    rec.fw_patch = patch;
    rec.crc8     = eeprom_crc8((const uint8_t *)&rec, 5U);
    return eeprom_write_page_ack_poll(BOOT_EEPROM_BLOCK0_ADDR, 0x00U,
                                      (const uint8_t *)&rec, sizeof(rec));
}
