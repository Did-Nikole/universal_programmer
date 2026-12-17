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
