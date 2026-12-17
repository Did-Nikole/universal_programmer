#include "ws2812b.h"

#ifndef HOST_TEST
#include "board_pins.h"
#include "stm32f405_regs.h"

/*
 * Cycle-accurate inline ARM Thumb-2 assembly WS2812B driver at 168 MHz (5.95 ns/cycle):
 *   Bit period = 1.25 us (~210 cycles)
 *   '0': T0H = 0.40 us (~67 cycles), T0L = 0.85 us (~143 cycles)
 *   '1': T1H = 0.80 us (~134 cycles), T1L = 0.45 us (~76 cycles)
 *   Total 24-bit frame = ~30 us with PRIMASK saved, masked, and restored immediately.
 */
static void ws2812b_delay_cycles(uint32_t loops) {
    __asm__ volatile(
        "1:\n"
        "  subs %0, %0, #1\n"
        "  bne  1b\n"
        : "+r"(loops)
        :
        : "cc"
    );
}

void ws2812b_write_rgb(uint8_t r, uint8_t g, uint8_t b) {
    /* WS2812B wire order is GRB, MSB first */
    const uint32_t grb = ((uint32_t)g << 16U) | ((uint32_t)r << 8U) | (uint32_t)b;
    const uint32_t set_mask = (1UL << PIN_WS2812_BIT);
    const uint32_t clr_mask = (1UL << (PIN_WS2812_BIT + 16U));
    volatile uint32_t *const bsrr = &PIN_WS2812_PORT->BSRR;

    uint32_t primask = 0;
    __asm__ volatile("mrs %0, primask\n cpsid i\n" : "=r"(primask) :: "memory");

    for (int bit = 23; bit >= 0; --bit) {
        if ((grb >> (uint32_t)bit) & 1UL) {
            /* Logic '1': ~0.80 us HIGH, ~0.45 us LOW (3 cycles/loop at 168 MHz) */
            *bsrr = set_mask;
            ws2812b_delay_cycles(44U);
            *bsrr = clr_mask;
            ws2812b_delay_cycles(24U);
        } else {
            /* Logic '0': ~0.40 us HIGH, ~0.85 us LOW */
            *bsrr = set_mask;
            ws2812b_delay_cycles(21U);
            *bsrr = clr_mask;
            ws2812b_delay_cycles(47U);
        }
    }

    __asm__ volatile("msr primask, %0\n" :: "r"(primask) : "memory");
}
#else
void ws2812b_write_rgb(uint8_t r, uint8_t g, uint8_t b) {
    (void)r; (void)g; (void)b;
}
#endif

ws2812_rgb_t ws2812_fsm_eval(const ws2812_fsm_t *fsm, uint32_t now_ms) {
    ws2812_rgb_t c = {0, 0, 0};
    if (!fsm) {
        return c;
    }

    switch (fsm->state) {
        case LED_STATE_READY_GREEN:
            c.g = 48U;
            return c;

        case LED_STATE_PROGRAMMING_BLUE: {
            /* Gentle breathing blue (10..80) over a 1000 ms period */
            uint32_t phase = now_ms % 1000U;
            uint32_t level = (phase < 500U) ? phase : (1000U - phase);
            c.b = (uint8_t)(16U + (level * 64U) / 500U);
            return c;
        }

        case LED_STATE_WAITING_AMBER:
            c.r = 48U;
            c.g = 24U;
            return c;

        case LED_STATE_ERROR_RED_BLINK: {
            uint8_t blinks = fsm->error_code;
            if (blinks == 0U) {
                blinks = 1U;
            }
            if (blinks > 9U) {
                blinks = 9U;
            }
            /* Each blink = 200 ms ON + 200 ms OFF (400 ms), followed by 1500 ms pause */
            const uint32_t blink_window_ms = (uint32_t)blinks * 400U;
            const uint32_t cycle_ms = blink_window_ms + 1500U;
            const uint32_t t = now_ms % cycle_ms;
            if (t < blink_window_ms && (t % 400U) < 200U) {
                c.r = 80U;
            }
            return c;
        }
    }
    return c;
}

void ws2812_fsm_update(const ws2812_fsm_t *fsm, uint32_t now_ms) {
    ws2812_rgb_t rgb = ws2812_fsm_eval(fsm, now_ms);
    ws2812b_write_rgb(rgb.r, rgb.g, rgb.b);
}
