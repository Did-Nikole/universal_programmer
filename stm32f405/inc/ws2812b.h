#pragma once

#include <stdint.h>

typedef enum {
    LED_STATE_READY_GREEN = 0,   /* Self-test OK / Ready / PASS */
    LED_STATE_PROGRAMMING_BLUE,  /* Hold-to-arm / Programming in progress */
    LED_STATE_WAITING_AMBER,     /* Waiting for target / USB-MSC active */
    LED_STATE_ERROR_RED_BLINK,   /* Flashing red error code 1..9 */
} ws2812_state_t;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} ws2812_rgb_t;

typedef struct {
    ws2812_state_t state;
    uint8_t        error_code; /* 0 = OK, 1..9 = red blink count */
} ws2812_fsm_t;

/* Low-level cycle-accurate inline-ASM 24-bit GRB write (PRIMASK disabled ~30 us) */
void ws2812b_write_rgb(uint8_t r, uint8_t g, uint8_t b);

/* Compute the instantaneous RGB color for the status/error blink FSM at timestamp now_ms */
ws2812_rgb_t ws2812_fsm_eval(const ws2812_fsm_t *fsm, uint32_t now_ms);

/* Convenience helper: evaluate FSM and push RGB to hardware WS2812B */
void ws2812_fsm_update(const ws2812_fsm_t *fsm, uint32_t now_ms);
