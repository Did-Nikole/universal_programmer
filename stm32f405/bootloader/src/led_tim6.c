/**
 * @file led_tim6.c
 * @brief Non-blocking TIM6 (150 ms) WS2812B Status LED controller on PB2 (BOOT1)
 *        executed from SRAM (.RamFunc) so LED feedback never freezes during Flash erase.
 */

#include "led_tim6.h"
#include "board_v33.h"

static volatile LedState_t g_led_state = LED_STATE_OFF;
static volatile uint8_t    g_panic_blink_count = 0U;

/**
 * @brief Cycle-accurate inline ARM Thumb-2 WS2812B single-pixel writer in SRAM (.RamFunc)
 *        at 168 MHz (~30 us total with PRIMASK masked). Wire order: GRB MSB-first.
 */
__attribute__((section(".RamFunc"), noinline))
static void ws2812_write_rgb_ram(uint8_t r, uint8_t g, uint8_t b)
{
    const uint32_t grb = ((uint32_t)g << 16U) | ((uint32_t)r << 8U) | (uint32_t)b;
    const uint32_t set_mask = STATUS_LED_MASK;
    const uint32_t clr_mask = STATUS_LED_MASK << 16U;
    volatile uint32_t *const bsrr = &STATUS_LED_PORT->BSRR;

    uint32_t primask = 0UL;
    __asm__ volatile("mrs %0, primask\n cpsid i\n" : "=r"(primask) :: "memory");

    for (int bit = 23; bit >= 0; --bit) {
        uint32_t loops_hi, loops_lo;
        if (((grb >> (uint32_t)bit) & 1UL) != 0UL) {
            loops_hi = 44UL; /* ~0.80 us HIGH at 168 MHz */
            loops_lo = 24UL; /* ~0.45 us LOW  */
        } else {
            loops_hi = 21UL; /* ~0.40 us HIGH */
            loops_lo = 47UL; /* ~0.85 us LOW  */
        }
        *bsrr = set_mask;
        __asm__ volatile(
            "1:\n"
            "  subs %0, %0, #1\n"
            "  bne  1b\n"
            : "+r"(loops_hi) :: "cc"
        );
        *bsrr = clr_mask;
        __asm__ volatile(
            "2:\n"
            "  subs %0, %0, #1\n"
            "  bne  2b\n"
            : "+r"(loops_lo) :: "cc"
        );
    }

    __asm__ volatile("msr primask, %0\n" :: "r"(primask) : "memory");
}

void led_tim6_init(void)
{
    /* Enable GPIOB and configure PB2 (BOOT1 / WS2812_DIN) as push-pull output, initially LOW. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;

    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
    STATUS_LED_PORT->MODER = (STATUS_LED_PORT->MODER & ~(3UL << (STATUS_LED_PIN_NUM * 2U))) |
                             (1UL << (STATUS_LED_PIN_NUM * 2U));
    STATUS_LED_PORT->OTYPER &= ~STATUS_LED_MASK;
    STATUS_LED_PORT->PUPDR  &= ~(3UL << (STATUS_LED_PIN_NUM * 2U));

    ws2812_write_rgb_ram(0U, 0U, 0U);

    /* Configure TIM6 for 150 ms tick (APB1 timer clk = 84 MHz / 8400 / 1500 = 6.667 Hz). */
    RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;
    (void)RCC->APB1ENR;

    TIM6->CR1  = 0UL;
    TIM6->PSC  = 8399UL;
    TIM6->ARR  = 1499UL;
    TIM6->EGR  = TIM_EGR_UG;
    TIM6->SR   = 0UL;
    TIM6->DIER = TIM_DIER_UIE;

    nvic_set_priority(TIM6_DAC_IRQn, 6U);
    nvic_clear_pending_irq(TIM6_DAC_IRQn);
    nvic_enable_irq(TIM6_DAC_IRQn);

    TIM6->CR1 = TIM_CR1_CEN;
}

void led_tim6_deinit(void)
{
    TIM6->CR1  = 0UL;
    TIM6->DIER = 0UL;
    nvic_disable_irq(TIM6_DAC_IRQn);
    nvic_clear_pending_irq(TIM6_DAC_IRQn);

    ws2812_write_rgb_ram(0U, 0U, 0U);

    RCC->APB1RSTR |= RCC_APB1RSTR_TIM6RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM6RST;
    RCC->APB1ENR  &= ~RCC_APB1ENR_TIM6EN;

    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
    STATUS_LED_PORT->MODER &= ~(3UL << (STATUS_LED_PIN_NUM * 2U));
}

void led_set_state(LedState_t state)
{
    g_led_state = state;
}

void led_set_panic_code(uint8_t blink_count)
{
    g_panic_blink_count = blink_count;
    g_led_state = LED_STATE_PANIC;
}

/**
 * @brief TIM6 150 ms ISR placed in SRAM (.RamFunc) so WS2812B status never freezes
 *        during single-bank internal Flash erase or programming operations.
 */
__attribute__((section(".RamFunc")))
void TIM6_DAC_IRQHandler(void)
{
    static uint16_t tick_counter = 0U;

    if ((TIM6->SR & TIM_SR_UIF) != 0UL) {
        TIM6->SR = ~TIM_SR_UIF;
        tick_counter++;

        switch (g_led_state) {
            case LED_STATE_OFF:
                ws2812_write_rgb_ram(0U, 0U, 0U);
                tick_counter = 0U;
                break;

            case LED_STATE_PROGRAMMING:
                /* Blue heartbeat: 600 ms ON (4 ticks), 600 ms OFF (4 ticks). */
                if ((tick_counter % 8U) < 4U) {
                    ws2812_write_rgb_ram(0U, 0U, 64U);
                } else {
                    ws2812_write_rgb_ram(0U, 0U, 0U);
                }
                break;

            case LED_STATE_RECOVERING: {
                /* Amber double-pulse: 150 ms ON, 150 ms OFF, 150 ms ON, 900 ms OFF. */
                uint16_t phase = tick_counter % 9U;
                if ((phase == 0U) || (phase == 2U)) {
                    ws2812_write_rgb_ram(64U, 32U, 0U);
                } else {
                    ws2812_write_rgb_ram(0U, 0U, 0U);
                }
                break;
            }

            case LED_STATE_PANIC: {
                /* Red N-blink error code followed by 1500 ms dark pause. */
                uint8_t count = g_panic_blink_count;
                if (count == 0U) {
                    count = 1U;
                }
                uint16_t pulse_ticks = (uint16_t)count * 2U;
                uint16_t total_ticks = pulse_ticks + 10U;
                uint16_t phase = tick_counter % total_ticks;
                if ((phase < pulse_ticks) && ((phase % 2U) == 0U)) {
                    ws2812_write_rgb_ram(80U, 0U, 0U);
                } else {
                    ws2812_write_rgb_ram(0U, 0U, 0U);
                }
                break;
            }
        }
    }
}
