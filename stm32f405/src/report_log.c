#include "report_log.h"

#include <stdio.h>
#include <string.h>

const char *report_csv_header_line(void) {
    return "date,time,device_serial,status,action,package,protocol,"
           "target_family,chip_id,device_uid,vref_mv,hv_pulse,"
           "error_code,duration_ms,payload_crc32\n";
}

int report_format_csv_line(const report_entry_t *e, char *out_buf, size_t out_sz) {
    if (!e || !out_buf || out_sz == 0U) return -1;
    int n = snprintf(
        out_buf, out_sz,
        "%04u-%02u-%02u,%02u:%02u:%02u,%s,%s,%s,%s,%s,%s,0x%08lX,%s,%lu,%u,%u,%lu,0x%08lX\n",
        (unsigned)e->year, (unsigned)e->month, (unsigned)e->day,
        (unsigned)e->hour, (unsigned)e->minute, (unsigned)e->second,
        e->device_serial,
        e->passed ? "PASS" : "FAIL",
        e->action,
        e->package,
        e->protocol,
        e->target_family,
        (unsigned long)e->chip_id,
        e->device_uid,
        (unsigned long)e->vref_mv,
        (unsigned)(e->hv_pulse ? 1U : 0U),
        (unsigned)e->error_code,
        (unsigned long)e->duration_ms,
        (unsigned long)e->payload_crc32
    );
    if (n < 0 || (size_t)n >= out_sz) return -1;
    return n;
}

uint32_t report_datetime_to_unix(uint16_t year, uint8_t month, uint8_t day,
                                 uint8_t hour, uint8_t minute, uint8_t second) {
    /* Howard Hinnant civil-from-days algorithm (valid 1970..2106) */
    int32_t y = (int32_t)year - (month <= 2U ? 1 : 0);
    int32_t era = (y >= 0 ? y : y - 399) / 400;
    uint32_t yoe = (uint32_t)(y - era * 400);
    uint32_t m = (uint32_t)month + (month > 2U ? (uint32_t)-3 : 9U);
    uint32_t doy = (153U * m + 2U) / 5U + (uint32_t)day - 1U;
    uint32_t doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    int64_t days = (int64_t)era * 146097LL + (int64_t)doe - 719468LL;
    if (days < 0) return 0UL;
    return (uint32_t)((uint64_t)days * 86400ULL +
                      (uint64_t)hour * 3600ULL +
                      (uint64_t)minute * 60ULL +
                      (uint64_t)second);
}

int report_format_log_line(uint32_t unix_ts, const char *level,
                           const report_entry_t *e,
                           char *out_buf, size_t out_sz) {
    if (!e || !out_buf || out_sz == 0U) return -1;
    if (!level) level = e->passed ? "success" : "error";
    int n = snprintf(
        out_buf, out_sz,
        "%lu [%s] %s pkg=%s proto=%s target=%s serial=%s id=0x%08lX uid=%s vref=%lumV hv=%u err=%u dur=%lums crc=0x%08lX\n",
        (unsigned long)unix_ts,
        level,
        e->action,
        e->package[0] ? e->package : "-",
        e->protocol,
        e->target_family[0] ? e->target_family : "-",
        e->device_serial[0] ? e->device_serial : "-",
        (unsigned long)e->chip_id,
        e->device_uid[0] ? e->device_uid : "-",
        (unsigned long)e->vref_mv,
        (unsigned)(e->hv_pulse ? 1U : 0U),
        (unsigned)e->error_code,
        (unsigned long)e->duration_ms,
        (unsigned long)e->payload_crc32
    );
    if (n < 0 || (size_t)n >= out_sz) return -1;
    return n;
}

int report_format_serial(const char *prefix, uint32_t number, uint32_t width,
                         char *out_buf, size_t out_sz) {
    if (!out_buf || out_sz == 0U) return -1;
    if (!prefix) prefix = "";
    if (width > 12U) width = 12U;
    int n = snprintf(out_buf, out_sz, "%s%0*lu", prefix, (int)width, (unsigned long)number);
    if (n < 0 || (size_t)n >= out_sz) return -1;
    return n;
}

int report_extract_last_line(const char *csv_buf, size_t csv_len,
                             char *out_line, size_t out_sz) {
    if (!csv_buf || csv_len == 0U || !out_line || out_sz == 0U) return -1;

    /* Walk backwards past trailing whitespace/newlines */
    size_t end = csv_len;
    while (end > 0U && (csv_buf[end - 1U] == '\n' || csv_buf[end - 1U] == '\r')) {
        --end;
    }
    if (end == 0U) return -1;

    size_t start = end;
    while (start > 0U && csv_buf[start - 1U] != '\n') {
        --start;
    }

    /* Reject if the only line in the file is the CSV header */
    if (start == 0U && end >= 5U && memcmp(csv_buf, "date,", 5) == 0) {
        return -1;
    }

    size_t len = end - start;
    if (len >= out_sz) len = out_sz - 1U;
    memcpy(out_line, csv_buf + start, len);
    out_line[len] = '\0';
    return 0;
}
