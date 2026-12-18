#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    char     device_serial[32];
    uint8_t  passed;          /* 1 = PASS, 0 = FAIL */
    char     action[12];      /* PROGRAM, ERASE, VERIFY */
    char     package[36];     /* e.g. motor_ctrl_v2.upkg */
    char     protocol[8];     /* SWD, JTAG, UPDI */
    char     target_family[24];
    uint32_t chip_id;
    char     device_uid[32];  /* e.g. 003A0021-3132510A-20363851 */
    uint32_t vref_mv;
    uint8_t  hv_pulse;
    uint8_t  error_code;      /* 0..9 matching WS2812B blink codes */
    uint32_t duration_ms;
    uint32_t payload_crc32;
} report_entry_t;

const char *report_csv_header_line(void);

/* Format a report_entry_t as a single CSV line (with trailing '\n').
 * Returns number of bytes written (excluding NUL), or -1 on buffer overflow. */
int report_format_csv_line(const report_entry_t *entry, char *out_buf, size_t out_sz);

/* Format a unified /programming.log line:
 * "<unix_ts> [success|error|info] <action> pkg=... proto=... target=... serial=... ..." */
int report_format_log_line(uint32_t unix_ts, const char *level,
                           const report_entry_t *entry,
                           char *out_buf, size_t out_sz);

/* Convert calendar date/time (UTC) to 32-bit Unix epoch seconds */
uint32_t report_datetime_to_unix(uint16_t year, uint8_t month, uint8_t day,
                                 uint8_t hour, uint8_t minute, uint8_t second);

/* Format a device serial string (e.g., prefix="MC2-", num=42, width=6 -> "MC2-000042"). */
int report_format_serial(const char *prefix, uint32_t number, uint32_t width,
                         char *out_buf, size_t out_sz);

/* Extract the last non-empty data line from a CSV buffer (for OLED "View Last Report").
 * Returns 0 on success, -1 if no data lines exist. */
int report_extract_last_line(const char *csv_buf, size_t csv_len,
                             char *out_line, size_t out_sz);
