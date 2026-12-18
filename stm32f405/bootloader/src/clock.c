/**
 * @file clock.c
 * @brief 16 MHz HSE -> 168 MHz SYSCLK / 48 MHz PLL48CLK setup and SysTick timer.
 */

#include "clock.h"
#include "board_v33.h"

/** @brief Maximum polling loops while waiting for HSE or PLL lock. */
#define CLOCK_TIMEOUT_LOOPS 2000000UL

static volatile uint32_t g_systick_ms = 0UL;

/** @brief SysTick interrupt handler (1 kHz). */
void SysTick_Handler(void)
{
    g_systick_ms++;
}

void systick_inc_ms(void)
{
    g_systick_ms++;
}

uint32_t systick_get_ms(void)
{
    return g_systick_ms;
}

void systick_delay_ms(uint32_t ms)
{
    uint32_t start = g_systick_ms;
    while ((uint32_t)(g_systick_ms - start) < ms) {
        __asm__ volatile("nop");
    }
}

void system_clock_init_168mhz(void)
{
    uint32_t loops = 0UL;

    /* Enable PWR clock and select Voltage Scale 1 for 168 MHz operation. */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_VOS;

    /* Enable 16 MHz external crystal oscillator (Y1 on PH0/PH1). */
    RCC->CR |= RCC_CR_HSEON;
    while (((RCC->CR & RCC_CR_HSERDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
        loops++;
    }

    if ((RCC->CR & RCC_CR_HSERDY) != 0UL) {
        /* 5 Flash wait states + Prefetch + I/D Cache for 168 MHz at 3.3V. */
        FLASH->ACR = FLASH_ACR_LATENCY_5WS | FLASH_ACR_PRFTEN |
                     FLASH_ACR_ICEN | FLASH_ACR_DCEN;

        /* Bus prescalers: AHB=/1 (168 MHz), APB1=/4 (42 MHz), APB2=/2 (84 MHz). */
        RCC->CFGR = (RCC->CFGR & ~((0xFUL << 4) | (0x7UL << 10) | (0x7UL << 13))) |
                    RCC_CFGR_PPRE1_DIV4 | RCC_CFGR_PPRE2_DIV2;

        /*
         * PLL for 8 MHz HSE (BOARD_PLL_M = 4):
         *   VCO_in  = 8 MHz / PLLM(4)   = 2 MHz
         *   VCO_out = 2 MHz * PLLN(168) = 336 MHz
         *   SYSCLK  = 336 MHz / PLLP(2) = 168 MHz
         *   PLL48   = 336 MHz / PLLQ(7) = 48 MHz (SDIO / USB)
         */
        RCC->CR &= ~RCC_CR_PLLON;
        while ((RCC->CR & RCC_CR_PLLRDY) != 0UL) {
            __asm__ volatile("nop");
        }

        RCC->PLLCFGR = (BOARD_PLL_M << 0) |
                       (168UL << 6) |
                       (0UL << 16) |
                       RCC_PLLCFGR_PLLSRC_HSE |
                       (7UL << 24);

        RCC->CR |= RCC_CR_PLLON;
        loops = 0UL;
        while (((RCC->CR & RCC_CR_PLLRDY) == 0UL) && (loops < CLOCK_TIMEOUT_LOOPS)) {
            loops++;
        }

        if ((RCC->CR & RCC_CR_PLLRDY) != 0UL) {
            RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_PLL;
            loops = 0UL;
            while (((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_PLL) &&
                   (loops < CLOCK_TIMEOUT_LOOPS)) {
                loops++;
            }
        }
    }

    /* Configure SysTick for 1 ms tick at 168 MHz. */
    SysTick->CTRL = 0UL;
    SysTick->LOAD = (BOARD_SYSCLK_HZ / 1000UL) - 1UL;
    SysTick->VAL  = 0UL;
    SysTick->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;
}

void system_clock_deinit_to_hsi(void)
{
    /* Turn HSI back on and switch SYSCLK to HSI before disabling PLL/HSE. */
    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0UL) {
        __asm__ volatile("nop");
    }

    RCC->CFGR &= ~RCC_CFGR_SW_MASK;
    while ((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_HSI) {
        __asm__ volatile("nop");
    }

    RCC->CR &= ~(RCC_CR_PLLON | RCC_CR_HSEON);
    RCC->CFGR = 0UL;
    FLASH->ACR = FLASH_ACR_LATENCY_0WS;
}
