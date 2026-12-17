#include "target_swd.h"
#include "board_pins.h"
#include "stm32f405_regs.h"

static void swd_half_cycle_delay(void) {
    for (volatile int i = 0; i < 8; ++i) {
        __asm__ volatile("nop");
    }
}

static void swd_dio_output(void) {
    gpio_mode(PIN_SWDIO_PORT, PIN_SWDIO_BIT, 1U);
    gpio_set(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT); /* A->B: Probe drives target */
}

static void swd_dio_input(void) {
    gpio_clear(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT); /* B->A: Target drives probe (Hi-Z) */
    gpio_mode(PIN_SWDIO_PORT, PIN_SWDIO_BIT, 0U);
}

static void swd_write_bit(uint8_t bit) {
    if (bit) gpio_set(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    else     gpio_clear(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    swd_half_cycle_delay();
    gpio_set(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    swd_half_cycle_delay();
    gpio_clear(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
}

static uint8_t swd_read_bit(void) {
    swd_half_cycle_delay();
    uint8_t v = (uint8_t)gpio_read(PIN_SWDIO_PORT, PIN_SWDIO_BIT);
    gpio_set(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    swd_half_cycle_delay();
    gpio_clear(PIN_SWCLK_PORT, PIN_SWCLK_BIT);
    return v;
}

static void swd_write_bits(uint32_t val, uint8_t count) {
    for (uint8_t i = 0U; i < count; ++i) {
        swd_write_bit((uint8_t)((val >> i) & 1UL));
    }
}

static uint8_t parity32(uint32_t v) {
    v ^= v >> 16U;
    v ^= v >> 8U;
    v ^= v >> 4U;
    v &= 0xFUL;
    return (uint8_t)((0x6996U >> v) & 1U);
}

void swd_init(void) {
    gpio_mode(PIN_SWCLK_PORT, PIN_SWCLK_BIT, 1U);
    gpio_speed(PIN_SWCLK_PORT, PIN_SWCLK_BIT, 3U);
    gpio_mode(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT, 1U);
    gpio_set(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT);

    gpio_mode(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT, 1U);
    gpio_speed(PIN_SWDIO_PORT, PIN_SWDIO_BIT, 3U);
    swd_dio_output();

    gpio_clear(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
    gpio_mode(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT, 1U);
    gpio_mode(PIN_NRST_IN_PORT, PIN_NRST_IN_BIT, 0U);
}

void swd_tristate(void) {
    /* Put both SN74LVC1T45 transceivers into B->A (target pins Hi-Z) */
    gpio_clear(PIN_SWCLK_DIR_PORT, PIN_SWCLK_DIR_BIT);
    gpio_clear(PIN_SWDIO_DIR_PORT, PIN_SWDIO_DIR_BIT);
    gpio_clear(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
}

void swd_target_reset(uint8_t assert_low) {
    if (assert_low) gpio_set(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
    else            gpio_clear(PIN_NRST_OUT_PORT, PIN_NRST_OUT_BIT);
}

int swd_transfer(uint8_t ap_ndp, uint8_t rnw, uint8_t addr, uint32_t *data) {
    const uint8_t a2 = (addr >> 2U) & 1U;
    const uint8_t a3 = (addr >> 3U) & 1U;
    const uint8_t par = (uint8_t)((ap_ndp ^ rnw ^ a2 ^ a3) & 1U);
    const uint8_t req = (uint8_t)(0x81U | (ap_ndp << 1U) | (rnw << 2U) |
                                  (a2 << 3U) | (a3 << 4U) | (par << 5U));

    for (int retry = 0; retry < 32; ++retry) {
        swd_dio_output();
        swd_write_bits(req, 8U);

        /* Turnaround + 3-bit ACK */
        swd_dio_input();
        (void)swd_read_bit();
        uint8_t ack = 0U;
        ack |= (uint8_t)(swd_read_bit() << 0U);
        ack |= (uint8_t)(swd_read_bit() << 1U);
        ack |= (uint8_t)(swd_read_bit() << 2U);

        if (ack == SWD_ACK_WAIT) {
            (void)swd_read_bit(); /* turnaround */
            board_delay_us(50U);
            continue;
        }
        if (ack != SWD_ACK_OK) {
            (void)swd_read_bit();
            return -1;
        }

        if (rnw) {
            uint32_t val = 0U;
            for (uint8_t i = 0U; i < 32U; ++i) {
                val |= ((uint32_t)swd_read_bit() << i);
            }
            uint8_t p = swd_read_bit();
            (void)swd_read_bit(); /* turnaround */
            swd_dio_output();
            swd_write_bits(0U, 8U); /* idle clocks */
            if (p != parity32(val)) return -2;
            if (data) *data = val;
            return 0;
        } else {
            (void)swd_read_bit(); /* turnaround */
            swd_dio_output();
            uint32_t val = data ? *data : 0UL;
            swd_write_bits(val, 32U);
            swd_write_bit(parity32(val));
            swd_write_bits(0U, 8U); /* idle clocks */
            return 0;
        }
    }
    return -3;
}

int swd_connect(uint32_t *out_idcode) {
    swd_init();
    swd_dio_output();
    /* Line reset (>= 50 clocks HIGH) */
    swd_write_bits(0xFFFFFFFFUL, 32U);
    swd_write_bits(0xFFFFFFFFUL, 24U);
    /* JTAG-to-SWD switch sequence 0xE79E (LSB first) */
    swd_write_bits(0xE79EUL, 16U);
    /* Second line reset + 8 idle LOW clocks */
    swd_write_bits(0xFFFFFFFFUL, 32U);
    swd_write_bits(0xFFFFFFFFUL, 24U);
    swd_write_bits(0x00UL, 8U);

    uint32_t idcode = 0U;
    if (swd_transfer(0U, 1U, 0x00U, &idcode) != 0) {
        return -1;
    }
    if (out_idcode) *out_idcode = idcode;

    /* Clear sticky errors in ABORT (0x00) and power up debug domain (CTRL/STAT 0x04) */
    uint32_t abort_val = 0x1EUL;
    (void)swd_transfer(0U, 0U, 0x00U, &abort_val);
    uint32_t ctrl = 0x50000000UL; /* CSYSPWRUPREQ | CDBGPWRUPREQ */
    if (swd_transfer(0U, 0U, 0x04U, &ctrl) != 0) {
        return -2;
    }
    return 0;
}

int swd_mem_read32(uint32_t addr, uint32_t *out_val) {
    uint32_t csw = 0x23000002UL; /* 32-bit word access */
    if (swd_transfer(1U, 0U, 0x00U, &csw) != 0) return -1;
    if (swd_transfer(1U, 0U, 0x04U, &addr) != 0) return -1;
    uint32_t dummy = 0U;
    if (swd_transfer(1U, 1U, 0x0CU, &dummy) != 0) return -1; /* posted AP read */
    return swd_transfer(0U, 1U, 0x0CU, out_val);             /* RDBUFF */
}

int swd_mem_write32(uint32_t addr, uint32_t val) {
    uint32_t csw = 0x23000002UL;
    if (swd_transfer(1U, 0U, 0x00U, &csw) != 0) return -1;
    if (swd_transfer(1U, 0U, 0x04U, &addr) != 0) return -1;
    return swd_transfer(1U, 0U, 0x0CU, &val);
}
