#pragma once

/* Exact STM32F405RGT6 (LQFP64) pin assignments matching kicad/PINOUT.md */

#define SYSCLK_HZ           168000000UL
#define APB1_CLK_HZ         42000000UL
#define APB2_CLK_HZ         84000000UL

/* ADC Voltage Monitoring */
#define PIN_VREF_SENSE_PORT GPIOA
#define PIN_VREF_SENSE_BIT  0U  /* PA0: ADC1_IN0 (100k / 100k divider) */
#ifdef TARGET_F429ZI
#define PIN_HV12_SENSE_PORT GPIOA
#define PIN_HV12_SENSE_BIT  3U  /* PA3: ADC1_IN3 (frees PA1 for ETH_RMII_REF_CLK) */
#define PIN_HV12_ADC_CH     3U
#else
#define PIN_HV12_SENSE_PORT GPIOA
#define PIN_HV12_SENSE_BIT  1U  /* PA1: ADC1_IN1 (100k / 22k divider) */
#define PIN_HV12_ADC_CH     1U
#endif

/* UPDI + 12V HV Control */
#ifdef TARGET_F429ZI
#define UPDI_USART          USART3
#define UPDI_USART_APB1_BIT 18U /* USART3EN */
#define PIN_UPDI_TX_PORT    GPIOD
#define PIN_UPDI_TX_BIT     8U  /* PD8: USART3_TX (AF7, frees PA2 ETH_MDIO) */
#define PIN_UPDI_RX_PORT    GPIOD
#define PIN_UPDI_RX_BIT     9U  /* PD9: USART3_RX (AF7, frees PA3 ADC1_IN3) */
#define PIN_UPDI_DIR_PORT   GPIOD
#define PIN_UPDI_DIR_BIT    10U /* PD10: SN74LXC1T45 DIR (frees PB14 OTG_HS_DM) */
#else
#define UPDI_USART          USART2
#define UPDI_USART_APB1_BIT 17U /* USART2EN */
#define PIN_UPDI_TX_PORT    GPIOA
#define PIN_UPDI_TX_BIT     2U  /* PA2: USART2_TX (AF7) */
#define PIN_UPDI_RX_PORT    GPIOA
#define PIN_UPDI_RX_BIT     3U  /* PA3: USART2_RX (AF7) */
#define PIN_UPDI_DIR_PORT   GPIOB
#define PIN_UPDI_DIR_BIT    14U /* PB14: SN74LVC1T45 DIR (1=TX, 0=RX) */
#endif
#define PIN_HV_BOOST_PORT   GPIOB
#define PIN_HV_BOOST_BIT    12U /* PB12: MT3608 EN (10k pull-down) */
#define PIN_HV_PULSE_PORT   GPIOB
#define PIN_HV_PULSE_BIT    10U /* PB10: DG419DY IN + AO3401A gate (10k pull-down) */

/* Target SWD / JTAG */
#define PIN_SWDIO_PORT      GPIOA
#define PIN_SWDIO_BIT       4U  /* PA4 */
#ifdef TARGET_F429ZI
#define PIN_SWDIO_DIR_PORT  GPIOF
#define PIN_SWDIO_DIR_BIT   6U  /* PF6 (frees PC1 ETH_MDC) */
#else
#define PIN_SWDIO_DIR_PORT  GPIOC
#define PIN_SWDIO_DIR_BIT   1U  /* PC1 */
#endif
#define PIN_SWCLK_PORT      GPIOA
#define PIN_SWCLK_BIT       5U  /* PA5 */
#define PIN_SWCLK_DIR_PORT  GPIOC
#define PIN_SWCLK_DIR_BIT   0U  /* PC0 */
#define PIN_TDI_PORT        GPIOC
#define PIN_TDI_BIT         2U  /* PC2 */
#define PIN_TDI_DIR_PORT    GPIOC
#define PIN_TDI_DIR_BIT     3U  /* PC3 */
#ifdef TARGET_F429ZI
#define PIN_TDO_PORT        GPIOF
#define PIN_TDO_BIT         7U  /* PF7 (frees PC4 ETH_RMII_RXD0) */
#define PIN_NRST_OUT_PORT   GPIOF
#define PIN_NRST_OUT_BIT    8U  /* PF8 (frees PC5 ETH_RMII_RXD1) */
#else
#define PIN_TDO_PORT        GPIOC
#define PIN_TDO_BIT         4U  /* PC4 */
#define PIN_NRST_OUT_PORT   GPIOC
#define PIN_NRST_OUT_BIT    5U  /* PC5: 2N7002 open-drain active-high */
#endif
#define PIN_NRST_IN_PORT    GPIOB
#define PIN_NRST_IN_BIT     13U /* PB13: SN74LXC1T45 sense */
#define PIN_I2C_PU_EN_PORT  GPIOB
#define PIN_I2C_PU_EN_BIT   9U  /* PB9: Switchable 4.7k I2C pull-ups (U14/U15 DIR) */

/* User Interface: EC11 Select Encoder + Dedicated PROG Button + OLED + WS2812B + Buzzer */
#define PIN_ENC_A_PORT      GPIOA
#define PIN_ENC_A_BIT       6U  /* PA6: TIM3_CH1 (AF2) */
#ifdef TARGET_F429ZI
#define PIN_ENC_B_PORT      GPIOB
#define PIN_ENC_B_BIT       5U  /* PB5: TIM3_CH2 (AF2, frees PA7 ETH_RMII_CRS_DV) */
#else
#define PIN_ENC_B_PORT      GPIOA
#define PIN_ENC_B_BIT       7U  /* PA7: TIM3_CH2 (AF2) */
#endif
#define PIN_ENC_SW_PORT     GPIOB
#define PIN_ENC_SW_BIT      0U  /* PB0: Active-low select button */
#define PIN_PROG_BTN_PORT   GPIOB
#define PIN_PROG_BTN_BIT    1U  /* PB1: Active-low 2s hold-to-program button */
#define PIN_OLED_SCL_PORT   GPIOB
#define PIN_OLED_SCL_BIT    6U  /* PB6: I2C1_SCL (AF4) */
#define PIN_OLED_SDA_PORT   GPIOB
#define PIN_OLED_SDA_BIT    7U  /* PB7: I2C1_SDA (AF4) */
#define PIN_BUZZER_PORT     GPIOB
#define PIN_BUZZER_BIT      8U  /* PB8: TIM4_CH3 (AF2) */
#define PIN_WS2812_PORT     GPIOB
#define PIN_WS2812_BIT      2U  /* PB2 (BOOT1): ASM bit-banged -> 330R -> WS2812B (3.3V) */
#ifdef TARGET_F429ZI
#define PIN_SD_CD_PORT      GPIOD
#define PIN_SD_CD_BIT       3U  /* PD3: microSD card detect (frees PB15 OTG_HS_DP) */
#else
#define PIN_SD_CD_PORT      GPIOB
#define PIN_SD_CD_BIT       15U /* PB15: microSD card detect (active-low) */
#endif

/* Optional Wi-Fi Companion Header (J7: WIFI_EXP_8P) */
#define PIN_WIFI_TX_PORT    GPIOA
#define PIN_WIFI_TX_BIT     9U  /* PA9:  USART1_TX (AF7) */
#define PIN_WIFI_RX_PORT    GPIOA
#define PIN_WIFI_RX_BIT     10U /* PA10: USART1_RX (AF7) */
#define PIN_WIFI_EN_PORT    GPIOC
#define PIN_WIFI_EN_BIT     6U  /* PC6:  Wi-Fi module reset/enable */
#define PIN_WIFI_IO0_PORT   GPIOC
#define PIN_WIFI_IO0_BIT    7U  /* PC7:  Wi-Fi boot / IRQ */
#define PIN_WIFI_RTS_PORT   GPIOA
#define PIN_WIFI_RTS_BIT    8U  /* PA8:  Wi-Fi flow-control / busy */

/* Optional DNP Programmable DUT Power Supply (U17 TPS63000 + U18 MCP4018 + U19 AP2171W + U20 LM66100) */
#define PIN_DUT_PWR_EN_PORT    GPIOE
#define PIN_DUT_PWR_EN_BIT     0U  /* PE0: Active-high enable (R35 10k pull-down -> OFF at boot) */
#define PIN_DUT_PWR_FAULT_PORT GPIOE
#define PIN_DUT_PWR_FAULT_BIT  1U  /* PE1: Active-low overcurrent /FLG from AP2171W (R36 10k pull-up) */

/* Optional DNP 8 MB SPI PSRAM (U21 ESP-PSRAM64H / Adafruit 4677 on SPI4, SOIC-8) */
#define PIN_PSRAM_SCK_PORT     GPIOE
#define PIN_PSRAM_SCK_BIT      2U  /* PE2: SPI4_SCK  (AF5) */
#define PIN_PSRAM_CS_PORT      GPIOE
#define PIN_PSRAM_CS_BIT       4U  /* PE4: SPI4_CS_N (R37 10k pull-up) */
#define PIN_PSRAM_MISO_PORT    GPIOE
#define PIN_PSRAM_MISO_BIT     5U  /* PE5: SPI4_MISO (AF5) */
#define PIN_PSRAM_MOSI_PORT    GPIOE
#define PIN_PSRAM_MOSI_BIT     6U  /* PE6: SPI4_MOSI (AF5) */

/* System time & ADC helpers implemented in system_stm32f405.c */
#include <stdint.h>

typedef struct {
    uint16_t year;   /* e.g. 2026 */
    uint8_t  month;  /* 1..12 */
    uint8_t  day;    /* 1..31 */
    uint8_t  hour;   /* 0..23 */
    uint8_t  minute; /* 0..59 */
    uint8_t  second; /* 0..59 */
} rtc_datetime_t;

void     board_init(void);
uint32_t board_millis(void);
void     board_delay_ms(uint32_t ms);
void     board_delay_us(uint32_t us);
uint32_t board_read_vref_mv(void);
uint32_t board_read_hv12_mv(void);
void     board_buzzer_beep(uint32_t freq_hz, uint32_t duration_ms);
int16_t  board_encoder_delta(void);
uint8_t  board_encoder_pressed(void);
uint8_t  board_prog_button_pressed(void);
uint8_t  board_sd_present(void);
void     board_rtc_get(rtc_datetime_t *dt);
void     board_rtc_set(const rtc_datetime_t *dt);
