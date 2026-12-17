#include "target_jtag.h"
#include "board_pins.h"
#include "stm32f405_regs.h"

static void jtag_delay(void) {
    for (volatile int i = 0; i < 12; ++i) {
        __asm__ volatile("nop");
    }
}

static uint8_t jtag_clock_bit(uint8_t tms, uint8_t tdi) {
    if (tms) gpio_set(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    else     gpio_clear(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    if (tdi) gpio_set(PIN_TDI_PORT, PIN_TDI_BIT);
    else     gpio_clear(PIN_TDI_PORT, PIN_TDI_BIT);
    jtag_delay();
    gpio_set(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    uint8_t tdo = (uint8_t)gpio_read(PIN_TDO_PORT, PIN_TDO_BIT);
    jtag_delay();
    gpio_clear(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    return tdo;
}

void jtag_init(void) {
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

void jtag_tristate(void) {
    gpio_clear(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT);
    gpio_clear(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT);
    gpio_clear(PIN_TDI_DIR_PORT, PIN_TDI_DIR_BIT);
}

void jtag_tap_reset(void) {
    for (int i = 0; i < 6; ++i) {
        (void)jtag_clock_bit(1U, 0U);
    }
    (void)jtag_clock_bit(0U, 0U); /* Run-Test/Idle */
}

uint32_t jtag_shift_dr32(uint32_t tdi_val, uint8_t bit_count) {
    /* From Run-Test/Idle -> Select-DR -> Capture-DR -> Shift-DR */
    (void)jtag_clock_bit(1U, 0U);
    (void)jtag_clock_bit(0U, 0U);
    (void)jtag_clock_bit(0U, 0U);

    uint32_t tdo_val = 0U;
    for (uint8_t i = 0U; i < bit_count; ++i) {
        uint8_t last = (i + 1U == bit_count) ? 1U : 0U;
        uint8_t bit = jtag_clock_bit(last, (uint8_t)((tdi_val >> i) & 1UL));
        tdo_val |= ((uint32_t)bit << i);
    }
    /* Exit1-DR -> Update-DR -> Run-Test/Idle */
    (void)jtag_clock_bit(1U, 0U);
    (void)jtag_clock_bit(0U, 0U);
    return tdo_val;
}

int jtag_read_idcode(uint32_t *out_idcode) {
    jtag_init();
    jtag_tap_reset();
    uint32_t id = jtag_shift_dr32(0UL, 32U);
    if (out_idcode) *out_idcode = id;
    /* Valid JTAG IDCODE always has LSB == 1 and is neither 0x00000000 nor 0xFFFFFFFF */
    if ((id & 1UL) == 0UL || id == 0xFFFFFFFFUL) {
        return -1;
    }
    return 0;
}
