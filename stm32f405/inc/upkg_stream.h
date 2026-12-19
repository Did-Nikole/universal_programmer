#pragma once

#include <stddef.h>
#include <stdint.h>

typedef enum {
    UPKG_PROTO_SWD        = 1,
    UPKG_PROTO_JTAG       = 2,
    UPKG_PROTO_UPDI       = 3,
    UPKG_PROTO_SPI_FLASH  = 4,
    UPKG_PROTO_AVR_ISP    = 5,
    UPKG_PROTO_I2C_EEPROM = 6,
} upkg_protocol_t;

typedef struct {
    uint8_t  enabled;
    uint32_t address;
    char     format[8];  /* "ascii" or "uint32" */
    char     prefix[16];
    uint32_t start;
    uint8_t  has_end;
    uint32_t end;        /* optional inclusive stop serial */
    uint32_t width;
} upkg_serial_cfg_t;

typedef struct {
    uint32_t        format_version;
    char            name[32];
    upkg_protocol_t protocol;
    char            target_family[24];
    uint8_t         has_expected_idcode;
    uint32_t        expected_idcode;
    uint32_t        clock_hz;
    uint32_t        vref_min_mv;
    uint32_t        vref_max_mv;
    uint32_t        dut_power_mv; /* 0 = OFF (external power), or 1200..5000 mV (optional DNP) */
    uint8_t         hv_updi_unlock;
    uint8_t         i2c_pullups;
    uint32_t        i2c_addr;
    uint32_t        page_size;
    uint8_t         mass_erase;
    uint8_t         verify;
    uint8_t         readout_protect;
    uint8_t         reset_after;
    upkg_serial_cfg_t serial;
    char            payload_file[32];
    uint32_t        payload_base_address;
    uint32_t        payload_size;
    uint32_t        payload_crc32;
} upkg_manifest_t;

typedef struct {
    char     name[100];
    uint32_t data_offset; /* byte offset of entry payload inside .upkg file */
    uint32_t size;
} upkg_tar_entry_t;

/* Streaming IEEE 802.3 CRC32 (matches pc/src/crc32.cpp) */
uint32_t upkg_crc32_update(uint32_t crc, const uint8_t *data, size_t len);

/* Parse a single 512-byte POSIX ustar header block.
 * Returns 1 if valid file header, 0 if zero/EOF block, -1 on checksum/format error. */
int upkg_parse_tar_header(const uint8_t block[512], uint32_t header_offset,
                          upkg_tar_entry_t *out_entry);

/* Zero-allocation parser for manifest.json. Returns 0 on success, <0 on error. */
int upkg_parse_manifest_json(const char *json, size_t len, upkg_manifest_t *out);
