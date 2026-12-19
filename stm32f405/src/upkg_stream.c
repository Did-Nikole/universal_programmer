#include "upkg_stream.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

uint32_t upkg_crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    uint32_t c = ~crc;
    for (size_t i = 0; i < len; ++i) {
        c ^= data[i];
        for (int b = 0; b < 8; ++b) {
            c = (c & 1UL) ? (0xEDB88320UL ^ (c >> 1U)) : (c >> 1U);
        }
    }
    return ~c;
}

static int parse_octal(const uint8_t *src, size_t width, uint32_t *out) {
    uint32_t val = 0U;
    size_t i = 0U;
    while (i < width && (src[i] == ' ' || src[i] == '\0')) {
        ++i;
    }
    for (; i < width; ++i) {
        if (src[i] == '\0' || src[i] == ' ') break;
        if (src[i] < '0' || src[i] > '7') return -1;
        val = (val << 3U) | (uint32_t)(src[i] - '0');
    }
    *out = val;
    return 0;
}

int upkg_parse_tar_header(const uint8_t block[512], uint32_t header_offset,
                          upkg_tar_entry_t *out_entry) {
    if (!block || !out_entry) return -1;

    uint8_t all_zero = 1U;
    for (size_t i = 0; i < 512U; ++i) {
        if (block[i] != 0U) {
            all_zero = 0U;
            break;
        }
    }
    if (all_zero) return 0;

    if (memcmp(block + 257, "ustar", 5) != 0) {
        return -1;
    }

    uint32_t stored_sum = 0U;
    if (parse_octal(block + 148, 8U, &stored_sum) != 0) {
        return -1;
    }
    uint32_t calc_sum = 0U;
    for (size_t i = 0; i < 512U; ++i) {
        calc_sum += (i >= 148U && i < 156U) ? (uint32_t)' ' : block[i];
    }
    if (calc_sum != stored_sum) {
        return -1;
    }

    uint32_t size = 0U;
    if (parse_octal(block + 124, 12U, &size) != 0) {
        return -1;
    }

    memset(out_entry, 0, sizeof(*out_entry));
    size_t n = 0U;
    while (n < 99U && block[n] != '\0') {
        out_entry->name[n] = (char)block[n];
        ++n;
    }
    out_entry->name[n] = '\0';
    out_entry->data_offset = header_offset + 512U;
    out_entry->size = size;
    return 1;
}

/* Locate a JSON key inside a slice [start, end) and return pointer to its value token */
static const char *find_json_value(const char *start, const char *end, const char *key) {
    const size_t klen = strlen(key);
    const char *p = start;
    while (p < end) {
        if (*p == '"') {
            const char *ks = p + 1;
            const char *ke = ks;
            while (ke < end && *ke != '"') {
                if (*ke == '\\' && ke + 1 < end) ++ke;
                ++ke;
            }
            if (ke < end && (size_t)(ke - ks) == klen && memcmp(ks, key, klen) == 0) {
                const char *q = ke + 1;
                while (q < end && isspace((unsigned char)*q)) ++q;
                if (q < end && *q == ':') {
                    ++q;
                    while (q < end && isspace((unsigned char)*q)) ++q;
                    return q;
                }
            }
            p = (ke < end) ? ke + 1 : end;
        } else {
            ++p;
        }
    }
    return NULL;
}

static int find_json_subobject(const char *start, const char *end, const char *key,
                               const char **sub_start, const char **sub_end) {
    const char *v = find_json_value(start, end, key);
    if (!v || v >= end || *v != '{') return -1;
    int depth = 0;
    const char *p = v;
    while (p < end) {
        if (*p == '{') ++depth;
        else if (*p == '}') {
            --depth;
            if (depth == 0) {
                *sub_start = v;
                *sub_end = p + 1;
                return 0;
            }
        }
        ++p;
    }
    return -1;
}

static int json_get_string(const char *start, const char *end, const char *key,
                           char *dst, size_t dst_sz) {
    const char *v = find_json_value(start, end, key);
    if (!v || v >= end || *v != '"') return -1;
    ++v;
    size_t i = 0U;
    while (v < end && *v != '"') {
        if (*v == '\\' && v + 1 < end) ++v;
        if (i + 1U < dst_sz) dst[i++] = *v;
        ++v;
    }
    dst[i] = '\0';
    return 0;
}

static int json_get_u32(const char *start, const char *end, const char *key, uint32_t *out) {
    const char *v = find_json_value(start, end, key);
    if (!v || v >= end) return -1;
    if (*v == '"') ++v;
    char buf[24];
    size_t i = 0U;
    while (v < end && i + 1U < sizeof(buf) &&
           (isalnum((unsigned char)*v) || *v == 'x' || *v == 'X')) {
        buf[i++] = *v++;
    }
    buf[i] = '\0';
    if (i == 0U) return -1;
    char *ep = NULL;
    unsigned long val = strtoul(buf, &ep, 0);
    if (ep == buf || *ep != '\0') return -1;
    *out = (uint32_t)val;
    return 0;
}

static int json_get_bool(const char *start, const char *end, const char *key, uint8_t *out) {
    const char *v = find_json_value(start, end, key);
    if (!v || v >= end) return -1;
    if ((size_t)(end - v) >= 4U && memcmp(v, "true", 4) == 0) {
        *out = 1U;
        return 0;
    }
    if ((size_t)(end - v) >= 5U && memcmp(v, "false", 5) == 0) {
        *out = 0U;
        return 0;
    }
    return -1;
}

int upkg_parse_manifest_json(const char *json, size_t len, upkg_manifest_t *out) {
    if (!json || len == 0U || !out) return -1;
    memset(out, 0, sizeof(*out));
    out->clock_hz = 4000000UL;
    out->vref_min_mv = 1100UL;
    out->vref_max_mv = 5500UL;
    out->i2c_addr = 0x50UL;
    out->page_size = 256UL;
    out->mass_erase = 1U;
    out->verify = 1U;
    out->reset_after = 1U;

    const char *s = json;
    const char *e = json + len;

    if (json_get_u32(s, e, "format_version", &out->format_version) != 0 ||
        out->format_version != 1U) {
        return -1;
    }
    if (json_get_string(s, e, "name", out->name, sizeof(out->name)) != 0 ||
        out->name[0] == '\0') {
        return -2;
    }

    char proto[16] = {0};
    if (json_get_string(s, e, "protocol", proto, sizeof(proto)) != 0) {
        return -3;
    }
    if (strcmp(proto, "swd") == 0) out->protocol = UPKG_PROTO_SWD;
    else if (strcmp(proto, "jtag") == 0) out->protocol = UPKG_PROTO_JTAG;
    else if (strcmp(proto, "updi") == 0) out->protocol = UPKG_PROTO_UPDI;
    else if (strcmp(proto, "spi_flash") == 0) out->protocol = UPKG_PROTO_SPI_FLASH;
    else if (strcmp(proto, "avr_isp") == 0) out->protocol = UPKG_PROTO_AVR_ISP;
    else if (strcmp(proto, "i2c_eeprom") == 0) out->protocol = UPKG_PROTO_I2C_EEPROM;
    else return -3;

    if (json_get_string(s, e, "target_family", out->target_family,
                        sizeof(out->target_family)) != 0) {
        return -4;
    }

    if (json_get_u32(s, e, "expected_idcode", &out->expected_idcode) == 0) {
        out->has_expected_idcode = 1U;
    }
    (void)json_get_u32(s, e, "clock_hz", &out->clock_hz);
    (void)json_get_u32(s, e, "vref_min_mv", &out->vref_min_mv);
    (void)json_get_u32(s, e, "vref_max_mv", &out->vref_max_mv);
    (void)json_get_u32(s, e, "dut_power_mv", &out->dut_power_mv);
    (void)json_get_bool(s, e, "hv_updi_unlock", &out->hv_updi_unlock);
    (void)json_get_bool(s, e, "i2c_pullups", &out->i2c_pullups);
    (void)json_get_u32(s, e, "i2c_addr", &out->i2c_addr);
    (void)json_get_u32(s, e, "page_size", &out->page_size);
    (void)json_get_bool(s, e, "mass_erase", &out->mass_erase);
    (void)json_get_bool(s, e, "verify", &out->verify);
    (void)json_get_bool(s, e, "readout_protect", &out->readout_protect);
    (void)json_get_bool(s, e, "reset_after", &out->reset_after);

    const char *ser_s = NULL, *ser_e = NULL;
    if (find_json_subobject(s, e, "serial", &ser_s, &ser_e) == 0) {
        (void)json_get_bool(ser_s, ser_e, "enabled", &out->serial.enabled);
        (void)json_get_u32(ser_s, ser_e, "address", &out->serial.address);
        (void)json_get_string(ser_s, ser_e, "format", out->serial.format, sizeof(out->serial.format));
        (void)json_get_string(ser_s, ser_e, "prefix", out->serial.prefix, sizeof(out->serial.prefix));
        (void)json_get_u32(ser_s, ser_e, "start", &out->serial.start);
        if (json_get_u32(ser_s, ser_e, "end", &out->serial.end) == 0) {
            out->serial.has_end = 1U;
        }
        (void)json_get_u32(ser_s, ser_e, "width", &out->serial.width);
    }

    const char *pay_s = NULL, *pay_e = NULL;
    if (find_json_subobject(s, e, "payload", &pay_s, &pay_e) != 0) {
        return -5;
    }
    if (json_get_string(pay_s, pay_e, "file", out->payload_file, sizeof(out->payload_file)) != 0 ||
        json_get_u32(pay_s, pay_e, "base_address", &out->payload_base_address) != 0 ||
        json_get_u32(pay_s, pay_e, "size", &out->payload_size) != 0 ||
        json_get_u32(pay_s, pay_e, "crc32", &out->payload_crc32) != 0) {
        return -6;
    }

    return 0;
}
