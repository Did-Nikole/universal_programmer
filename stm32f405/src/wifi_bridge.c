#include "wifi_bridge.h"

#include <string.h>

wifi_cmd_type_t wifi_bridge_parse_cmd(const char *line) {
    if (!line) return WIFI_CMD_NONE;
    if (strstr(line, "\"status\"") != NULL)   return WIFI_CMD_STATUS;
    if (strstr(line, "\"identify\"") != NULL) return WIFI_CMD_IDENTIFY;
    if (strstr(line, "\"program\"") != NULL)  return WIFI_CMD_PROGRAM;
    if (strstr(line, "\"verify\"") != NULL)   return WIFI_CMD_VERIFY;
    if (strstr(line, "\"erase\"") != NULL)    return WIFI_CMD_ERASE;
    if (strstr(line, "\"report\"") != NULL)   return WIFI_CMD_REPORT;
    return WIFI_CMD_NONE;
}

#ifndef HOST_TEST
#include "board_pins.h"
#include "stm32f405_regs.h"

static char   g_rx_line[192];
static size_t g_rx_pos = 0U;

void wifi_bridge_init(uint32_t baud_hz) {
    if (baud_hz == 0UL) baud_hz = 921600UL;

    RCC->APB2ENR |= (1UL << 4U); /* USART1EN */

    gpio_mode(PIN_WIFI_TX_PORT, PIN_WIFI_TX_BIT, 2U);
    gpio_mode(PIN_WIFI_RX_PORT, PIN_WIFI_RX_BIT, 2U);
    gpio_af(PIN_WIFI_TX_PORT, PIN_WIFI_TX_BIT, 7U); /* AF7 = USART1 */
    gpio_af(PIN_WIFI_RX_PORT, PIN_WIFI_RX_BIT, 7U);

    gpio_clear(PIN_WIFI_EN_PORT, PIN_WIFI_EN_BIT);
    gpio_mode(PIN_WIFI_EN_PORT, PIN_WIFI_EN_BIT, 1U);
    gpio_mode(PIN_WIFI_IO0_PORT, PIN_WIFI_IO0_BIT, 0U);
    gpio_mode(PIN_WIFI_RTS_PORT, PIN_WIFI_RTS_BIT, 0U);

    USART1->CR1 = 0U;
    USART1->BRR = (APB2_CLK_HZ + (baud_hz / 2UL)) / baud_hz;
    USART1->CR1 = (1UL << 13U) | (1UL << 3U) | (1UL << 2U); /* UE | TE | RE */
    g_rx_pos = 0U;
}

void wifi_bridge_enable(uint8_t enable) {
    if (enable) gpio_set(PIN_WIFI_EN_PORT, PIN_WIFI_EN_BIT);
    else        gpio_clear(PIN_WIFI_EN_PORT, PIN_WIFI_EN_BIT);
}

void wifi_bridge_send_str(const char *s) {
    if (!s) return;
    while (*s) {
        while ((USART1->SR & (1UL << 7U)) == 0U) {} /* TXE */
        USART1->DR = (uint8_t)*s++;
    }
}

wifi_cmd_type_t wifi_bridge_poll(char *line_out, size_t line_sz) {
    while (USART1->SR & (1UL << 5U)) { /* RXNE */
        char c = (char)(USART1->DR & 0xFFU);
        if (c == '\r') continue;
        if (c == '\n') {
            g_rx_line[g_rx_pos] = '\0';
            if (line_out && line_sz > 0U) {
                size_t n = (g_rx_pos < line_sz - 1U) ? g_rx_pos : (line_sz - 1U);
                memcpy(line_out, g_rx_line, n);
                line_out[n] = '\0';
            }
            g_rx_pos = 0U;
            return wifi_bridge_parse_cmd(g_rx_line);
        }
        if (g_rx_pos + 1U < sizeof(g_rx_line)) {
            g_rx_line[g_rx_pos++] = c;
        } else {
            g_rx_pos = 0U; /* overflow reset */
        }
    }
    return WIFI_CMD_NONE;
}
#endif
