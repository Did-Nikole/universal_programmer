#pragma once

#include <stdint.h>

void jtag_init(void);
void jtag_tristate(void);
void jtag_tap_reset(void);

/* Shift up to 32 bits through DR (returns captured TDO bits, LSB first) */
uint32_t jtag_shift_dr32(uint32_t tdi_val, uint8_t bit_count);

/* Reset TAP to Test-Logic-Reset -> Shift-DR and read 32-bit IDCODE */
int jtag_read_idcode(uint32_t *out_idcode);
