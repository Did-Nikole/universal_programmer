#pragma once

#include <stddef.h>
#include <stdint.h>

void updi_init(uint32_t baud_hz);
void updi_tristate(void);

/* Safely ramp MT3608 12V boost, verify 11.5V..12.5V via ADC, switch DG419DY + AO3401A
 * to inject a current-limited 12V pulse (clamped 100..1000 us), and disable boost.
 * Returns 0 on success, -5 if 12V boost rail failed to reach target window. */
int updi_hv_unlock_pulse(uint32_t pulse_us);

/* Transmit bytes over single-wire UPDI (8E2) and consume local echo */
int updi_send_bytes(const uint8_t *buf, size_t len);
int updi_recv_bytes(uint8_t *buf, size_t len, uint32_t timeout_ms);
