#pragma once

#include <stddef.h>
#include <stdint.h>

typedef enum {
    WIFI_CMD_NONE = 0,
    WIFI_CMD_STATUS,
    WIFI_CMD_IDENTIFY,
    WIFI_CMD_PROGRAM,
    WIFI_CMD_VERIFY,
    WIFI_CMD_ERASE,
    WIFI_CMD_REPORT,
} wifi_cmd_type_t;

void wifi_bridge_init(uint32_t baud_hz);
void wifi_bridge_enable(uint8_t enable);
void wifi_bridge_send_str(const char *s);

/* Non-blocking poll of USART1 RX line buffer; returns parsed command when '\n' arrives */
wifi_cmd_type_t wifi_bridge_poll(char *line_out, size_t line_sz);

/* Pure helper (unit-testable on host): classify a JSON command line */
wifi_cmd_type_t wifi_bridge_parse_cmd(const char *line);
