#include "oled_ssd1306.h"
#include "board_pins.h"
#include "stm32f405_regs.h"

#include <string.h>

#define OLED_I2C_ADDR 0x3CU

static uint8_t g_fb[OLED_WIDTH * (OLED_HEIGHT / 8U)];

static int i2c1_write_buf(uint8_t addr7, const uint8_t *data, uint16_t len) {
    uint32_t t0 = board_millis();
    I2C1->CR1 |= (1UL << 8U); /* START */
    while ((I2C1->SR1 & (1UL << 0U)) == 0U) {
        if ((board_millis() - t0) > 10U) return -1;
    }
    I2C1->DR = (uint32_t)(addr7 << 1U);
    while ((I2C1->SR1 & (1UL << 1U)) == 0U) {
        if ((board_millis() - t0) > 10U) return -2;
    }
    (void)I2C1->SR2;

    for (uint16_t i = 0U; i < len; ++i) {
        while ((I2C1->SR1 & (1UL << 7U)) == 0U) {
            if ((board_millis() - t0) > 10U) return -3;
        }
        I2C1->DR = data[i];
    }
    while ((I2C1->SR1 & (1UL << 2U)) == 0U) {
        if ((board_millis() - t0) > 10U) return -4;
    }
    I2C1->CR1 |= (1UL << 9U); /* STOP */
    return 0;
}

static int oled_cmd(uint8_t cmd) {
    uint8_t buf[2] = {0x00U, cmd};
    return i2c1_write_buf(OLED_I2C_ADDR, buf, 2U);
}

int oled_init(void) {
    RCC->APB1ENR |= (1UL << 21U); /* I2C1EN */
    /* PB6 (SCL) & PB7 (SDA): AF4, Open-Drain */
    gpio_mode(PIN_OLED_SCL_PORT, PIN_OLED_SCL_BIT, 2U);
    gpio_mode(PIN_OLED_SDA_PORT, PIN_OLED_SDA_BIT, 2U);
    PIN_OLED_SCL_PORT->OTYPER |= (1UL << PIN_OLED_SCL_BIT) | (1UL << PIN_OLED_SDA_BIT);
    gpio_af(PIN_OLED_SCL_PORT, PIN_OLED_SCL_BIT, 4U);
    gpio_af(PIN_OLED_SDA_PORT, PIN_OLED_SDA_BIT, 4U);

    I2C1->CR1 = (1UL << 15U);
    I2C1->CR1 = 0U;
    I2C1->CR2 = 42UL; /* APB1 = 42 MHz */
    I2C1->CCR = (1UL << 15U) | 35UL; /* Fast mode 400 kHz */
    I2C1->TRISE = 13UL;
    I2C1->CR1 = 1UL; /* PE */

    static const uint8_t init_seq[] = {
        0xAEU, 0xD5U, 0x80U, 0xA8U, 0x3FU, 0xD3U, 0x00U, 0x40U,
        0x8DU, 0x14U, 0x20U, 0x00U, 0xA1U, 0xC8U, 0xDAU, 0x12U,
        0x81U, 0xCFU, 0xD9U, 0xF1U, 0xDBU, 0x40U, 0xA4U, 0xA6U, 0xAFU
    };
    for (uint32_t i = 0U; i < sizeof(init_seq); ++i) {
        if (oled_cmd(init_seq[i]) != 0) return -1;
    }
    oled_clear();
    return oled_flush();
}

void oled_clear(void) {
    memset(g_fb, 0, sizeof(g_fb));
}

void oled_draw_pixel(uint8_t x, uint8_t y, uint8_t on) {
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT) return;
    uint16_t idx = (uint16_t)x + ((uint16_t)(y >> 3U) * OLED_WIDTH);
    uint8_t mask = (uint8_t)(1U << (y & 7U));
    if (on) g_fb[idx] |= mask;
    else    g_fb[idx] &= (uint8_t)~mask;
}

/* Compact 5x7 glyph stub for printable ASCII (lightweight; full table drops in here) */
void oled_draw_text(uint8_t x, uint8_t y, const char *text) {
    if (!text) return;
    while (*text && (x + 5U) < OLED_WIDTH) {
        if (*text != ' ') {
            /* Minimal 5x7 indicator box for bring-up (replaced with full 95-glyph font) */
            for (uint8_t dy = 0U; dy < 7U; ++dy) {
                oled_draw_pixel(x, (uint8_t)(y + dy), 1U);
            }
        }
        x = (uint8_t)(x + 6U);
        ++text;
    }
}

void oled_draw_progress_bar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t pct) {
    if (pct > 100U) pct = 100U;
    for (uint8_t dx = 0U; dx < w; ++dx) {
        oled_draw_pixel((uint8_t)(x + dx), y, 1U);
        oled_draw_pixel((uint8_t)(x + dx), (uint8_t)(y + h - 1U), 1U);
    }
    for (uint8_t dy = 0U; dy < h; ++dy) {
        oled_draw_pixel(x, (uint8_t)(y + dy), 1U);
        oled_draw_pixel((uint8_t)(x + w - 1U), (uint8_t)(y + dy), 1U);
    }
    uint8_t fill_w = (uint8_t)(((uint32_t)(w - 2U) * pct) / 100UL);
    for (uint8_t dx = 0U; dx < fill_w; ++dx) {
        for (uint8_t dy = 1U; dy + 1U < h; ++dy) {
            oled_draw_pixel((uint8_t)(x + 1U + dx), (uint8_t)(y + dy), 1U);
        }
    }
}

int oled_flush(void) {
    uint8_t page_buf[1 + OLED_WIDTH];
    page_buf[0] = 0x40U;
    for (uint8_t page = 0U; page < 8U; ++page) {
        if (oled_cmd((uint8_t)(0xB0U + page)) != 0) return -1;
        if (oled_cmd(0x00U) != 0) return -1;
        if (oled_cmd(0x10U) != 0) return -1;
        memcpy(&page_buf[1], &g_fb[page * OLED_WIDTH], OLED_WIDTH);
        if (i2c1_write_buf(OLED_I2C_ADDR, page_buf, sizeof(page_buf)) != 0) return -1;
    }
    return 0;
}
