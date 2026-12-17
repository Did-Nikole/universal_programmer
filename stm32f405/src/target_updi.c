#include "target_updi.h"
#include "board_pins.h"
#include "stm32f405_regs.h"

void updi_init(uint32_t baud_hz) {
    if (baud_hz == 0U) baud_hz = 115200UL;

    RCC->APB1ENR |= (1UL << 17U); /* USART2EN */

    /* PA2 (USART2_TX) & PA3 (USART2_RX) AF7 */
    gpio_mode(PIN_UPDI_TX_PORT, PIN_UPDI_TX_BIT, 2U);
    gpio_mode(PIN_UPDI_RX_PORT, PIN_UPDI_RX_BIT, 2U);
    gpio_af(PIN_UPDI_TX_PORT, PIN_UPDI_TX_BIT, 7U);
    gpio_af(PIN_UPDI_RX_PORT, PIN_UPDI_RX_BIT, 7U);

    /* UPDI level shifter DIR (PB14) defaults to RX (Hi-Z) */
    gpio_clear(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT);
    gpio_mode(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT, 1U);

    /* 8E2 framing: 9-bit word (8 data + 1 even parity -> M=1, PCE=1, PS=0), 2 stop bits */
    USART2->CR1 = 0U;
    USART2->BRR = (APB1_CLK_HZ + (baud_hz / 2UL)) / baud_hz;
    USART2->CR2 = (2UL << 12U); /* 2 stop bits */
    USART2->CR1 = (1UL << 13U) | (1UL << 12U) | (1UL << 10U) | (1UL << 3U) | (1UL << 2U);
}

void updi_tristate(void) {
    gpio_clear(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT);
    gpio_clear(PIN_HV_PULSE_PORT, PIN_HV_PULSE_BIT);
    gpio_clear(PIN_HV_BOOST_PORT, PIN_HV_BOOST_BIT);
}

int updi_hv_unlock_pulse(uint32_t pulse_us) {
    /* Clamp pulse width to safe AVR HV-UPDI spec (100 us .. 1000 us) */
    if (pulse_us < 100U)  pulse_us = 100U;
    if (pulse_us > 1000U) pulse_us = 1000U;

    /* 1. Put UPDI transceiver in RX (Hi-Z) and ensure pulse switch is OFF */
    gpio_clear(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT);
    gpio_clear(PIN_HV_PULSE_PORT, PIN_HV_PULSE_BIT);

    /* 2. Enable MT3608 12V boost and wait up to 25 ms for 11.5V..12.5V */
    gpio_set(PIN_HV_BOOST_PORT, PIN_HV_BOOST_BIT);
    uint8_t rail_ok = 0U;
    for (int i = 0; i < 25; ++i) {
        board_delay_ms(1U);
        uint32_t mv = board_read_hv12_mv();
        if (mv >= 11500UL && mv <= 12500UL) {
            rail_ok = 1U;
            break;
        }
    }

    if (!rail_ok) {
        gpio_clear(PIN_HV_BOOST_PORT, PIN_HV_BOOST_BIT);
        return -5; /* Error code 5: 12V HV boost rail fault */
    }

    /* 3. Fire break-before-make DG419DY + AO3401A 12V pulse (150R current-limited) */
    gpio_set(PIN_HV_PULSE_PORT, PIN_HV_PULSE_BIT);
    board_delay_us(pulse_us);
    gpio_clear(PIN_HV_PULSE_PORT, PIN_HV_PULSE_BIT);

    /* 4. Shut down 12V boost immediately and allow line to settle */
    gpio_clear(PIN_HV_BOOST_PORT, PIN_HV_BOOST_BIT);
    board_delay_us(100U);
    return 0;
}

int updi_send_bytes(const uint8_t *buf, size_t len) {
    if (!buf) return -1;
    gpio_set(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT); /* Probe -> Target */
    for (size_t i = 0U; i < len; ++i) {
        while ((USART2->SR & (1UL << 7U)) == 0U) {} /* TXE */
        USART2->DR = buf[i];
        /* Consume local echo through R21 (1k) */
        uint32_t t0 = board_millis();
        while ((USART2->SR & (1UL << 5U)) == 0U) {
            if ((board_millis() - t0) > 10U) {
                gpio_clear(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT);
                return -1;
            }
        }
        (void)USART2->DR;
    }
    while ((USART2->SR & (1UL << 6U)) == 0U) {} /* TC */
    gpio_clear(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT); /* Return to RX Hi-Z */
    return 0;
}

int updi_recv_bytes(uint8_t *buf, size_t len, uint32_t timeout_ms) {
    if (!buf) return -1;
    gpio_clear(PIN_UPDI_DIR_PORT, PIN_UPDI_DIR_BIT);
    for (size_t i = 0U; i < len; ++i) {
        uint32_t t0 = board_millis();
        while ((USART2->SR & (1UL << 5U)) == 0U) {
            if ((board_millis() - t0) > timeout_ms) {
                return -1;
            }
        }
        buf[i] = (uint8_t)(USART2->DR & 0xFFU);
    }
    return 0;
}
