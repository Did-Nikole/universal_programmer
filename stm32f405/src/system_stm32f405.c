#include "board_pins.h"
#include "stm32f405_regs.h"

static volatile uint32_t g_systick_ms = 0;
static int16_t g_last_enc_cnt = 0;

void SysTick_Handler(void) {
    g_systick_ms++;
}

uint32_t board_millis(void) {
    return g_systick_ms;
}

void board_delay_ms(uint32_t ms) {
    const uint32_t start = g_systick_ms;
    while ((g_systick_ms - start) < ms) {
        __asm__ volatile("nop");
    }
}

void board_delay_us(uint32_t us) {
    const uint32_t start = DWT_CYCCNT;
    const uint32_t ticks = us * (SYSCLK_HZ / 1000000UL);
    while ((DWT_CYCCNT - start) < ticks) {
        __asm__ volatile("nop");
    }
}

static void clock_init_168mhz(void) {
    /* Enable Power interface clock & set Voltage Scaling 1 */
    RCC->APB1ENR |= (1UL << 28U);
    PWR->CR |= (1UL << 14U);

    /* Enable HSE (16 MHz external crystal) */
    RCC->CR |= (1UL << 16U);
    while ((RCC->CR & (1UL << 17U)) == 0U) {}

    /* Configure Flash: 5 wait states + prefetch + I/D cache */
    FLASH->ACR = (5UL << 0U) | (1UL << 8U) | (1UL << 9U) | (1UL << 10U);

    /* PLL: HSE=16MHz / M=8 -> 2MHz * N=168 -> 336MHz / P=2 -> 168MHz SYSCLK, / Q=7 -> 48MHz USB */
    RCC->PLLCFGR = (8UL << 0U) | (168UL << 6U) | (0UL << 16U) | (1UL << 22U) | (7UL << 24U);
    RCC->CR |= (1UL << 24U);
    while ((RCC->CR & (1UL << 25U)) == 0U) {}

    /* AHB=168MHz (/1), APB1=42MHz (/4), APB2=84MHz (/2) */
    RCC->CFGR = (5UL << 10U) | (4UL << 13U);
    RCC->CFGR |= 2UL; /* Switch SYSCLK to PLL */
    while (((RCC->CFGR >> 2U) & 3UL) != 2UL) {}
}

static void rtc_init_lse(void) {
    /* Unlock backup domain */
    PWR->CR |= (1UL << 8U);
    /* Enable 32.768 kHz LSE crystal if not already running */
    if ((RCC->BDCR & (1UL << 15U)) == 0U) {
        RCC->BDCR |= (1UL << 0U); /* LSEON */
        uint32_t timeout = 2000000U;
        while (((RCC->BDCR & (1UL << 1U)) == 0U) && (--timeout > 0U)) {}
        if (timeout > 0U) {
            RCC->BDCR = (RCC->BDCR & ~(3UL << 8U)) | (1UL << 8U) | (1UL << 15U); /* LSE + RTCEN */
        }
    }
}

static void adc1_init(void) {
    RCC->APB2ENR |= (1UL << 8U); /* ADC1EN */
    /* VREF_SENSE (PA0) and HV_12V_SENSE (PA3 on F429ZI, PA1 on others) as analog */
    gpio_mode(PIN_VREF_SENSE_PORT, PIN_VREF_SENSE_BIT, 3U);
    gpio_mode(PIN_HV12_SENSE_PORT, PIN_HV12_SENSE_BIT, 3U);

    ADC_COMMON->CCR = (1UL << 16U); /* PCLK2 / 4 = 21 MHz */
    ADC1->SMPR2 = (4UL << 0U) | (4UL << (PIN_HV12_ADC_CH * 3U)); /* 84 cycles sample time */
    ADC1->CR2 = (1UL << 0U); /* ADON */
}

static uint16_t adc1_read_channel(uint8_t ch) {
    ADC1->SQR1 = 0U; /* 1 conversion */
    ADC1->SQR3 = (uint32_t)(ch & 0x1FU);
    ADC1->CR2 |= (1UL << 30U); /* SWSTART */
    while ((ADC1->SR & (1UL << 1U)) == 0U) {} /* EOC */
    return (uint16_t)(ADC1->DR & 0x0FFFU);
}

uint32_t board_read_vref_mv(void) {
    /* 100k / 100k divider -> VREF = 2 * V_ADC; V_ADC = raw * 3300 / 4095 */
    uint32_t sum = 0U;
    for (int i = 0; i < 8; ++i) {
        sum += adc1_read_channel(0U);
    }
    const uint32_t avg = sum / 8U;
    return (avg * 6600UL) / 4095UL;
}

uint32_t board_read_hv12_mv(void) {
    /* 100k / 22k divider -> V_HV = (122/22) * V_ADC */
    uint32_t sum = 0U;
    for (int i = 0; i < 8; ++i) {
        sum += adc1_read_channel(PIN_HV12_ADC_CH);
    }
    const uint32_t avg = sum / 8U;
    return (avg * 3300UL * 122UL) / (4095UL * 22UL);
}

static void encoder_init(void) {
    RCC->APB1ENR |= (1UL << 1U); /* TIM3EN */
    gpio_mode(PIN_ENC_A_PORT, PIN_ENC_A_BIT, 2U);
    gpio_mode(PIN_ENC_B_PORT, PIN_ENC_B_BIT, 2U);
    gpio_af(PIN_ENC_A_PORT, PIN_ENC_A_BIT, 2U); /* AF2 = TIM3 */
    gpio_af(PIN_ENC_B_PORT, PIN_ENC_B_BIT, 2U);
    gpio_pupd(PIN_ENC_A_PORT, PIN_ENC_A_BIT, 1U);
    gpio_pupd(PIN_ENC_B_PORT, PIN_ENC_B_BIT, 1U);

    TIM3->ARR = 0xFFFFU;
    TIM3->CCMR1 = (1UL << 0U) | (1UL << 8U) | (0xFUL << 4U) | (0xFUL << 12U);
    TIM3->SMCR = 3UL; /* Encoder mode 3 */
    TIM3->CR1 = 1UL;  /* CEN */
    g_last_enc_cnt = (int16_t)TIM3->CNT;
}

int16_t board_encoder_delta(void) {
    int16_t now = (int16_t)TIM3->CNT;
    int16_t diff = (int16_t)(now - g_last_enc_cnt);
    /* EC11 produces 4 edges per detent */
    int16_t detents = (int16_t)(diff / 4);
    if (detents != 0) {
        g_last_enc_cnt = (int16_t)(g_last_enc_cnt + detents * 4);
    }
    return detents;
}

uint8_t board_encoder_pressed(void) {
    return (gpio_read(PIN_ENC_SW_PORT, PIN_ENC_SW_BIT) == 0U) ? 1U : 0U;
}

uint8_t board_prog_button_pressed(void) {
    return (gpio_read(PIN_PROG_BTN_PORT, PIN_PROG_BTN_BIT) == 0U) ? 1U : 0U;
}

uint8_t board_sd_present(void) {
    return (gpio_read(PIN_SD_CD_PORT, PIN_SD_CD_BIT) == 0U) ? 1U : 0U;
}

void board_buzzer_beep(uint32_t freq_hz, uint32_t duration_ms) {
    if (freq_hz == 0U || duration_ms == 0U) return;
    /* Simple TIM4_CH3 PWM tone on PB8 */
    RCC->APB1ENR |= (1UL << 2U); /* TIM4EN */
    uint32_t period = (APB1_CLK_HZ * 2UL) / freq_hz;
    TIM4->PSC = 0U;
    TIM4->ARR = period - 1U;
    TIM4->CCR3 = period / 2U;
    TIM4->CCMR2 = (6UL << 4U) | (1UL << 3U); /* PWM mode 1 on CH3 */
    TIM4->CCER = (1UL << 8U); /* CC3E */
    TIM4->CR1 = 1UL;
    board_delay_ms(duration_ms);
    TIM4->CR1 = 0U;
    TIM4->CCER = 0U;
}

static uint8_t bcd_to_bin(uint8_t bcd) {
    return (uint8_t)(((bcd >> 4U) * 10U) + (bcd & 0x0FU));
}

static uint8_t bin_to_bcd(uint8_t bin) {
    return (uint8_t)(((bin / 10U) << 4U) | (bin % 10U));
}

void board_rtc_get(rtc_datetime_t *dt) {
    if (!dt) return;
    uint32_t tr = RTC->TR;
    uint32_t dr = RTC->DR;
    dt->year   = (uint16_t)(2000U + bcd_to_bin((uint8_t)((dr >> 16U) & 0xFFU)));
    dt->month  = bcd_to_bin((uint8_t)((dr >> 8U) & 0x1FU));
    dt->day    = bcd_to_bin((uint8_t)(dr & 0x3FU));
    dt->hour   = bcd_to_bin((uint8_t)((tr >> 16U) & 0x3FU));
    dt->minute = bcd_to_bin((uint8_t)((tr >> 8U) & 0x7FU));
    dt->second = bcd_to_bin((uint8_t)(tr & 0x7FU));
}

void board_rtc_set(const rtc_datetime_t *dt) {
    if (!dt) return;
    PWR->CR |= (1UL << 8U);
    RTC->WPR = 0xCAU;
    RTC->WPR = 0x53U;
    RTC->ISR |= (1UL << 7U); /* INIT */
    while ((RTC->ISR & (1UL << 6U)) == 0U) {} /* INITF */
    uint8_t yr = (dt->year >= 2000U) ? (uint8_t)(dt->year - 2000U) : 0U;
    RTC->DR = ((uint32_t)bin_to_bcd(yr) << 16U) |
              ((uint32_t)bin_to_bcd(dt->month) << 8U) |
              (uint32_t)bin_to_bcd(dt->day);
    RTC->TR = ((uint32_t)bin_to_bcd(dt->hour) << 16U) |
              ((uint32_t)bin_to_bcd(dt->minute) << 8U) |
              (uint32_t)bin_to_bcd(dt->second);
    RTC->ISR &= ~(1UL << 7U);
    RTC->WPR = 0xFFU;
}

void board_init(void) {
    clock_init_168mhz();

    /* Enable DWT cycle counter for microsecond delays */
    CoreDebug_DEMCR |= (1UL << 24U);
    DWT_CYCCNT = 0U;
    DWT_CTRL |= 1UL;

    /* Configure SysTick for 1 ms interrupts */
    SysTick->LOAD = (SYSCLK_HZ / 1000UL) - 1UL;
    SysTick->VAL = 0U;
    SysTick->CTRL = 7UL; /* CLKSOURCE | TICKINT | ENABLE */

    /* Enable GPIOA..GPIOD clocks (+ GPIOE..GPIOG on F429ZI) */
#ifdef TARGET_F429ZI
    RCC->AHB1ENR |= (1UL << 0U) | (1UL << 1U) | (1UL << 2U) | (1UL << 3U) |
                    (1UL << 4U) | (1UL << 5U) | (1UL << 6U);
#else
    RCC->AHB1ENR |= (1UL << 0U) | (1UL << 1U) | (1UL << 2U) | (1UL << 3U);
#endif

    /* Ensure 12V HV boost, HV pulse, and switchable I2C pull-ups default LOW immediately! */
    gpio_clear(PIN_HV_BOOST_PORT, PIN_HV_BOOST_BIT);
    gpio_clear(PIN_HV_PULSE_PORT, PIN_HV_PULSE_BIT);
    gpio_clear(PIN_I2C_PU_EN_PORT, PIN_I2C_PU_EN_BIT);
    gpio_mode(PIN_HV_BOOST_PORT, PIN_HV_BOOST_BIT, 1U);
    gpio_mode(PIN_HV_PULSE_PORT, PIN_HV_PULSE_BIT, 1U);
    gpio_mode(PIN_I2C_PU_EN_PORT, PIN_I2C_PU_EN_BIT, 1U);

    /* WS2812B data output on PB2 (BOOT1) */
    gpio_clear(PIN_WS2812_PORT, PIN_WS2812_BIT);
    gpio_mode(PIN_WS2812_PORT, PIN_WS2812_BIT, 1U);
    gpio_speed(PIN_WS2812_PORT, PIN_WS2812_BIT, 3U);

    /* Buzzer PWM AF2 on PB8 */
    gpio_mode(PIN_BUZZER_PORT, PIN_BUZZER_BIT, 2U);
    gpio_af(PIN_BUZZER_PORT, PIN_BUZZER_BIT, 2U);

    /* Buttons & SD_CD inputs with pull-ups */
    gpio_mode(PIN_ENC_SW_PORT, PIN_ENC_SW_BIT, 0U);
    gpio_pupd(PIN_ENC_SW_PORT, PIN_ENC_SW_BIT, 1U);
    gpio_mode(PIN_PROG_BTN_PORT, PIN_PROG_BTN_BIT, 0U);
    gpio_pupd(PIN_PROG_BTN_PORT, PIN_PROG_BTN_BIT, 1U);
    gpio_mode(PIN_SD_CD_PORT, PIN_SD_CD_BIT, 0U);
    gpio_pupd(PIN_SD_CD_PORT, PIN_SD_CD_BIT, 1U);

    adc1_init();
    encoder_init();
    rtc_init_lse();
}

/* Shared bootloader clock helpers used by bootloader/src/i2c_eeprom.c in app builds. */
uint32_t systick_get_ms(void) {
    return board_millis();
}

void systick_delay_ms(uint32_t ms) {
    board_delay_ms(ms);
}
