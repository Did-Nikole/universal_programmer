#include "target_spi_i2c.h"
#include "board_pins.h"
#include "stm32f405_regs.h"

void target_i2c_set_pullups(uint8_t enable) {
    if (enable) gpio_set(PIN_I2C_PU_EN_PORT, PIN_I2C_PU_EN_BIT);
    else        gpio_clear(PIN_I2C_PU_EN_PORT, PIN_I2C_PU_EN_BIT);
}

/* ==================== SPI Master (J5: SCK=SWCLK, MOSI=TDI, MISO=TDO, CS_N=SWDIO) ==================== */

static void spi_half_delay(void) {
    for (volatile int i = 0; i < 8; ++i) {
        __asm__ volatile("nop");
    }
}

static void spi_cs(uint8_t active_low) {
    if (active_low) gpio_clear(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    else            gpio_set(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
}

void target_spi_init(void) {
    target_i2c_set_pullups(0U);
    gpio_clear(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    gpio_set(PIN_SWDIO_PORT, PIN_SWDIO_BIT); /* CS_N idle HIGH */
    gpio_clear(PIN_TDI_PORT, PIN_TDI_BIT);

    gpio_mode(PIN_SWCLK_PORT, PIN_SWCLK_BIT, 1U);
    gpio_mode(PIN_SWDIO_PORT, PIN_SWDIO_BIT, 1U);
    gpio_mode(PIN_TDI_PORT, PIN_TDI_BIT, 1U);
    gpio_mode(PIN_TDO_PORT, PIN_TDO_BIT, 0U);

    gpio_mode(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT, 1U);
    gpio_mode(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT, 1U);
    gpio_mode(PIN_TDI_DIR_PORT, PIN_TDI_DIR_BIT, 1U);

    gpio_set(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT);
    gpio_set(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT);
    gpio_set(PIN_TDI_DIR_PORT, PIN_TDI_DIR_BIT);
}

void target_spi_tristate(void) {
    gpio_clear(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT);
    gpio_clear(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT);
    gpio_clear(PIN_TDI_DIR_PORT, PIN_TDI_DIR_BIT);
    gpio_clear(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
}

uint8_t target_spi_xfer(uint8_t tx_byte) {
    uint8_t rx = 0U;
    for (int bit = 7; bit >= 0; --bit) {
        if ((tx_byte >> bit) & 1U) gpio_set(PIN_TDI_PORT, PIN_TDI_BIT);
        else                       gpio_clear(PIN_TDI_PORT, PIN_TDI_BIT);
        spi_half_delay();
        gpio_set(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
        rx = (uint8_t)((rx << 1U) | (uint8_t)gpio_read(PIN_TDO_PORT, PIN_TDO_BIT));
        spi_half_delay();
        gpio_clear(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    }
    return rx;
}

static int spi_flash_wait_ready(uint32_t timeout_ms) {
    uint32_t t0 = board_millis();
    while ((board_millis() - t0) < timeout_ms) {
        spi_cs(1U);
        (void)target_spi_xfer(0x05U); /* RDSR */
        uint8_t sr = target_spi_xfer(0xFFU);
        spi_cs(0U);
        if ((sr & 0x01U) == 0U) return 0;
        board_delay_ms(1U);
    }
    return -1;
}

int spi_flash_read_jedec_id(uint32_t *out_jedec_id) {
    target_spi_init();
    spi_cs(1U);
    (void)target_spi_xfer(0x9FU);
    uint32_t mfr = target_spi_xfer(0xFFU);
    uint32_t mem = target_spi_xfer(0xFFU);
    uint32_t cap = target_spi_xfer(0xFFU);
    spi_cs(0U);

    uint32_t id = (mfr << 16U) | (mem << 8U) | cap;
    if (out_jedec_id) *out_jedec_id = id;
    if (id == 0x000000UL || id == 0xFFFFFFUL) return -1;
    return 0;
}

int spi_flash_chip_erase(void) {
    spi_cs(1U);
    (void)target_spi_xfer(0x06U); /* WREN */
    spi_cs(0U);
    spi_cs(1U);
    (void)target_spi_xfer(0xC7U); /* Chip Erase */
    spi_cs(0U);
    return spi_flash_wait_ready(30000UL);
}

int spi_flash_read(uint32_t addr, uint8_t *buf, size_t len) {
    if (!buf) return -1;
    spi_cs(1U);
    (void)target_spi_xfer(0x03U); /* READ */
    (void)target_spi_xfer((uint8_t)(addr >> 16U));
    (void)target_spi_xfer((uint8_t)(addr >> 8U));
    (void)target_spi_xfer((uint8_t)(addr & 0xFFU));
    for (size_t i = 0U; i < len; ++i) {
        buf[i] = target_spi_xfer(0xFFU);
    }
    spi_cs(0U);
    return 0;
}

int spi_flash_page_program(uint32_t addr, const uint8_t *buf, size_t len) {
    if (!buf || len == 0U || len > 256U) return -1;
    spi_cs(1U);
    (void)target_spi_xfer(0x06U); /* WREN */
    spi_cs(0U);
    spi_cs(1U);
    (void)target_spi_xfer(0x02U); /* PP */
    (void)target_spi_xfer((uint8_t)(addr >> 16U));
    (void)target_spi_xfer((uint8_t)(addr >> 8U));
    (void)target_spi_xfer((uint8_t)(addr & 0xFFU));
    for (size_t i = 0U; i < len; ++i) {
        (void)target_spi_xfer(buf[i]);
    }
    spi_cs(0U);
    return spi_flash_wait_ready(50UL);
}

int avr_isp_read_signature(uint32_t *out_sig24) {
    target_spi_init();
    gpio_set(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT); /* Assert target RESET LOW */
    board_delay_ms(25UL);

    /* Programming Enable: 0xAC 0x53 0x00 0x00 (echo 0x53 on byte 3) */
    (void)target_spi_xfer(0xACU);
    (void)target_spi_xfer(0x53U);
    uint8_t echo = target_spi_xfer(0x00U);
    (void)target_spi_xfer(0x00U);
    if (echo != 0x53U) {
        gpio_clear(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
        return -1;
    }

    uint32_t sig = 0U;
    for (uint8_t i = 0U; i < 3U; ++i) {
        (void)target_spi_xfer(0x30U);
        (void)target_spi_xfer(0x00U);
        (void)target_spi_xfer(i);
        sig = (sig << 8U) | target_spi_xfer(0x00U);
    }
    if (out_sig24) *out_sig24 = sig;
    gpio_clear(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
    return 0;
}

/* ==================== Open-Drain Emulated I2C Master (SCL=SWCLK, SDA=SWDIO) ==================== */

static void i2c_delay(void) {
    board_delay_us(5U); /* ~100 kHz standard mode */
}

static void i2c_scl_low(void) {
    gpio_clear(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    gpio_mode(PIN_SWCLK_PORT, PIN_SWCLK_BIT, 1U);
    gpio_set(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT); /* A->B: drive LOW */
}

static void i2c_scl_release(void) {
    gpio_clear(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT); /* B->A: Hi-Z (pull-up pulls HIGH) */
    gpio_mode(PIN_SWCLK_PORT, PIN_SWCLK_BIT, 0U);
}

static void i2c_sda_low(void) {
    gpio_clear(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    gpio_mode(PIN_SWDIO_PORT, PIN_SWDIO_BIT, 1U);
    gpio_set(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT); /* A->B: drive LOW */
}

static void i2c_sda_release(void) {
    gpio_clear(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT); /* B->A: Hi-Z (pull-up pulls HIGH) */
    gpio_mode(PIN_SWDIO_PORT, PIN_SWDIO_BIT, 0U);
}

static uint8_t i2c_sda_read(void) {
    return (uint8_t)gpio_read(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
}

void target_i2c_init(uint8_t enable_pullups) {
    gpio_mode(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT, 1U);
    gpio_mode(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT, 1U);
    i2c_scl_release();
    i2c_sda_release();
    target_i2c_set_pullups(enable_pullups);
    board_delay_us(50U);
}

void target_i2c_tristate(void) {
    i2c_scl_release();
    i2c_sda_release();
    target_i2c_set_pullups(0U);
}

static void i2c_start(void) {
    i2c_sda_release();
    i2c_scl_release();
    i2c_delay();
    i2c_sda_low();
    i2c_delay();
    i2c_scl_low();
    i2c_delay();
}

static void i2c_stop(void) {
    i2c_sda_low();
    i2c_delay();
    i2c_scl_release();
    i2c_delay();
    i2c_sda_release();
    i2c_delay();
}

static int i2c_write_byte(uint8_t byte) {
    for (int bit = 7; bit >= 0; --bit) {
        if ((byte >> bit) & 1U) i2c_sda_release();
        else                    i2c_sda_low();
        i2c_delay();
        i2c_scl_release();
        i2c_delay();
        i2c_scl_low();
    }
    i2c_sda_release();
    i2c_delay();
    i2c_scl_release();
    i2c_delay();
    uint8_t nack = i2c_sda_read();
    i2c_scl_low();
    return nack ? -1 : 0;
}

static uint8_t i2c_read_byte(uint8_t send_ack) {
    uint8_t val = 0U;
    i2c_sda_release();
    for (int bit = 7; bit >= 0; --bit) {
        i2c_delay();
        i2c_scl_release();
        i2c_delay();
        val = (uint8_t)((val << 1U) | i2c_sda_read());
        i2c_scl_low();
    }
    if (send_ack) i2c_sda_low();
    else          i2c_sda_release();
    i2c_delay();
    i2c_scl_release();
    i2c_delay();
    i2c_scl_low();
    i2c_sda_release();
    return val;
}

int i2c_eeprom_probe(uint8_t addr7) {
    i2c_start();
    int rc = i2c_write_byte((uint8_t)(addr7 << 1U));
    i2c_stop();
    return rc;
}

int i2c_eeprom_read(uint8_t addr7, uint16_t mem_addr, uint8_t addr16,
                    uint8_t *buf, size_t len) {
    if (!buf || len == 0U) return -1;
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr7 << 1U)) != 0) { i2c_stop(); return -1; }
    if (addr16 && i2c_write_byte((uint8_t)(mem_addr >> 8U)) != 0) { i2c_stop(); return -1; }
    if (i2c_write_byte((uint8_t)(mem_addr & 0xFFU)) != 0) { i2c_stop(); return -1; }

    i2c_start();
    if (i2c_write_byte((uint8_t)((addr7 << 1U) | 1U)) != 0) { i2c_stop(); return -1; }
    for (size_t i = 0U; i < len; ++i) {
        buf[i] = i2c_read_byte((i + 1U < len) ? 1U : 0U);
    }
    i2c_stop();
    return 0;
}

int i2c_eeprom_write_page(uint8_t addr7, uint16_t mem_addr, uint8_t addr16,
                          const uint8_t *buf, size_t len) {
    if (!buf || len == 0U) return -1;
    i2c_start();
    if (i2c_write_byte((uint8_t)(addr7 << 1U)) != 0) { i2c_stop(); return -1; }
    if (addr16 && i2c_write_byte((uint8_t)(mem_addr >> 8U)) != 0) { i2c_stop(); return -1; }
    if (i2c_write_byte((uint8_t)(mem_addr & 0xFFU)) != 0) { i2c_stop(); return -1; }
    for (size_t i = 0U; i < len; ++i) {
        if (i2c_write_byte(buf[i]) != 0) { i2c_stop(); return -1; }
    }
    i2c_stop();

    /* ACK polling up to 15 ms for internal EEPROM write cycle */
    for (int t = 0; t < 15; ++t) {
        board_delay_ms(1UL);
        if (i2c_eeprom_probe(addr7) == 0) return 0;
    }
    return -2;
}
