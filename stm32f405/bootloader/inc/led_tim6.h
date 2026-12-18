/**
 * @file led_tim6.h
 * @brief Non-blocking TIM6 (150 ms) Status LED state machine on PB2 (.RamFunc).
 */

#ifndef LED_TIM6_H
#define LED_TIM6_H

#include <stdint.h>

/** @brief Status LED operational patterns driven by TIM6_DAC_IRQHandler. */
typedef enum {
    LED_STATE_OFF = 0,     /**< PB2 held LOW continuously */
    LED_STATE_PROGRAMMING, /**< Steady ~0.8 Hz heartbeat (600 ms ON / 600 ms OFF) */
    LED_STATE_RECOVERING,  /**< Double-pulse heartbeat (150/150/150/900 ms) */
    LED_STATE_PANIC        /**< N blinks (150 ms ON/OFF) + 1500 ms dark pause */
} LedState_t;

/** @brief Configure PB2 as push-pull Status LED output (initially LOW) and start TIM6. */
void led_tim6_init(void);

/** @brief Stop TIM6, disable TIM6_DAC_IRQn, and de-initialize PB2 before app jump. */
void led_tim6_deinit(void);

/** @brief Set the active Status LED pattern. */
void led_set_state(LedState_t state);

/**
 * @brief Enter LED_STATE_PANIC with the specified diagnostic blink count (5..8).
 * @param blink_count Number of 150 ms pulses per cycle.
 */
void led_set_panic_code(uint8_t blink_count);

#endif /* LED_TIM6_H */
