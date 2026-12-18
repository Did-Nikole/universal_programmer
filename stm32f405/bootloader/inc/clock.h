/**
 * @file clock.h
 * @brief System clock setup (16 MHz HSE -> 168 MHz SYSCLK / 48 MHz SDIO) and SysTick.
 */

#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

/** @brief Configure 16 MHz HSE -> 168 MHz PLL + 1 ms SysTick interrupt. */
void system_clock_init_168mhz(void);

/** @brief Reset RCC back to 16 MHz internal HSI before jumping to user application. */
void system_clock_deinit_to_hsi(void);

/** @brief Return monotonic millisecond counter driven by SysTick_Handler. */
uint32_t systick_get_ms(void);

/** @brief Busy-wait delay in milliseconds using SysTick. */
void systick_delay_ms(uint32_t ms);

/** @brief Increment millisecond tick (invoked by SysTick_Handler). */
void systick_inc_ms(void);

#endif /* CLOCK_H */
