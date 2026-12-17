#pragma once

#include <stdint.h>

#define SWD_ACK_OK    0x1U
#define SWD_ACK_WAIT  0x2U
#define SWD_ACK_FAULT 0x4U

void swd_init(void);
void swd_tristate(void);
void swd_target_reset(uint8_t assert_low);

/* Connect to SW-DP (line reset + JTAG-to-SWD switch) and read DP IDCODE.
 * Returns 0 on success, <0 on error. */
int swd_connect(uint32_t *out_idcode);

/* Low-level SWD DP/AP 32-bit transfer (ap_ndp: 0=DP, 1=AP; rnw: 1=Read, 0=Write) */
int swd_transfer(uint8_t ap_ndp, uint8_t rnw, uint8_t addr, uint32_t *data);

/* Read 32-bit target memory word via MEM-AP (requires swd_connect first) */
int swd_mem_read32(uint32_t addr, uint32_t *out_val);
int swd_mem_write32(uint32_t addr, uint32_t val);
