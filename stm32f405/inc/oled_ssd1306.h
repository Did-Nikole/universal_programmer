#pragma once

#include <stdint.h>

#define OLED_WIDTH  128U
#define OLED_HEIGHT 64U

int  oled_init(void);
void oled_clear(void);
void oled_draw_pixel(uint8_t x, uint8_t y, uint8_t on);
void oled_draw_text(uint8_t x, uint8_t y, const char *text);
void oled_draw_progress_bar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t pct);
int  oled_flush(void);
