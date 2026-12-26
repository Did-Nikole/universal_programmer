#pragma once

#include <stdint.h>

#define __IO volatile

/* Core Cortex-M4 registers */
typedef struct {
    __IO uint32_t CTRL;
    __IO uint32_t LOAD;
    __IO uint32_t VAL;
    __IO uint32_t CALIB;
} SysTick_Type;

#define SYSTICK_BASE    0xE000E010UL
#define SysTick         ((SysTick_Type *)SYSTICK_BASE)

#define SCB_CPACR       (*(__IO uint32_t *)0xE000ED88UL)
#define CoreDebug_DEMCR (*(__IO uint32_t *)0xE000EDFCUL)
#define DWT_CTRL        (*(__IO uint32_t *)0xE0001000UL)
#define DWT_CYCCNT      (*(__IO uint32_t *)0xE0001004UL)

/* Peripheral base addresses */
#define APB1PERIPH_BASE 0x40000000UL
#define APB2PERIPH_BASE 0x40010000UL
#define AHB1PERIPH_BASE 0x40020000UL

#define GPIOA_BASE      (AHB1PERIPH_BASE + 0x0000UL)
#define GPIOB_BASE      (AHB1PERIPH_BASE + 0x0400UL)
#define GPIOC_BASE      (AHB1PERIPH_BASE + 0x0800UL)
#define GPIOD_BASE      (AHB1PERIPH_BASE + 0x0C00UL)
#define GPIOE_BASE      (AHB1PERIPH_BASE + 0x1000UL)
#define GPIOF_BASE      (AHB1PERIPH_BASE + 0x1400UL)
#define GPIOG_BASE      (AHB1PERIPH_BASE + 0x1800UL)
#define GPIOH_BASE      (AHB1PERIPH_BASE + 0x1C00UL)
#define RCC_BASE        (AHB1PERIPH_BASE + 0x3800UL)
#define FLASH_R_BASE    (AHB1PERIPH_BASE + 0x3C00UL)

#define TIM3_BASE       (APB1PERIPH_BASE + 0x0400UL)
#define TIM4_BASE       (APB1PERIPH_BASE + 0x0800UL)
#define RTC_BASE        (APB1PERIPH_BASE + 0x2800UL)
#define USART2_BASE     (APB1PERIPH_BASE + 0x4400UL)
#define USART3_BASE     (APB1PERIPH_BASE + 0x4800UL)
#define I2C1_BASE       (APB1PERIPH_BASE + 0x5400UL)
#define PWR_BASE        (APB1PERIPH_BASE + 0x7000UL)

#define USART1_BASE     (APB2PERIPH_BASE + 0x1000UL)
#define ADC1_BASE       (APB2PERIPH_BASE + 0x2000UL)
#define ADC_COMMON_BASE (APB2PERIPH_BASE + 0x2300UL)

typedef struct {
    __IO uint32_t MODER;
    __IO uint32_t OTYPER;
    __IO uint32_t OSPEEDR;
    __IO uint32_t PUPDR;
    __IO uint32_t IDR;
    __IO uint32_t ODR;
    __IO uint32_t BSRR;
    __IO uint32_t LCKR;
    __IO uint32_t AFR[2];
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t PLLCFGR;
    __IO uint32_t CFGR;
    __IO uint32_t CIR;
    __IO uint32_t AHB1RSTR;
    __IO uint32_t AHB2RSTR;
    __IO uint32_t AHB3RSTR;
    uint32_t RESERVED0;
    __IO uint32_t APB1RSTR;
    __IO uint32_t APB2RSTR;
    uint32_t RESERVED1[2];
    __IO uint32_t AHB1ENR;
    __IO uint32_t AHB2ENR;
    __IO uint32_t AHB3ENR;
    uint32_t RESERVED2;
    __IO uint32_t APB1ENR;
    __IO uint32_t APB2ENR;
    uint32_t RESERVED3[2];
    __IO uint32_t AHB1LPENR;
    __IO uint32_t AHB2LPENR;
    __IO uint32_t AHB3LPENR;
    uint32_t RESERVED4;
    __IO uint32_t APB1LPENR;
    __IO uint32_t APB2LPENR;
    uint32_t RESERVED5[2];
    __IO uint32_t BDCR;
    __IO uint32_t CSR;
} RCC_TypeDef;

typedef struct {
    __IO uint32_t ACR;
} FLASH_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t CSR;
} PWR_TypeDef;

typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t SMCR;
    __IO uint32_t DIER;
    __IO uint32_t SR;
    __IO uint32_t EGR;
    __IO uint32_t CCMR1;
    __IO uint32_t CCMR2;
    __IO uint32_t CCER;
    __IO uint32_t CNT;
    __IO uint32_t PSC;
    __IO uint32_t ARR;
    uint32_t RESERVED1;
    __IO uint32_t CCR1;
    __IO uint32_t CCR2;
    __IO uint32_t CCR3;
    __IO uint32_t CCR4;
} TIM_TypeDef;

typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t OAR1;
    __IO uint32_t OAR2;
    __IO uint32_t DR;
    __IO uint32_t SR1;
    __IO uint32_t SR2;
    __IO uint32_t CCR;
    __IO uint32_t TRISE;
} I2C_TypeDef;

typedef struct {
    __IO uint32_t SR;
    __IO uint32_t DR;
    __IO uint32_t BRR;
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t CR3;
    __IO uint32_t GTPR;
} USART_TypeDef;

typedef struct {
    __IO uint32_t SR;
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t SMPR1;
    __IO uint32_t SMPR2;
    __IO uint32_t JOFR[4];
    __IO uint32_t HTR;
    __IO uint32_t LTR;
    __IO uint32_t SQR1;
    __IO uint32_t SQR2;
    __IO uint32_t SQR3;
    __IO uint32_t JSQR;
    __IO uint32_t JDR[4];
    __IO uint32_t DR;
} ADC_TypeDef;

typedef struct {
    __IO uint32_t CSR;
    __IO uint32_t CCR;
    __IO uint32_t CDR;
} ADC_Common_TypeDef;

typedef struct {
    __IO uint32_t TR;
    __IO uint32_t DR;
    __IO uint32_t CR;
    __IO uint32_t ISR;
    __IO uint32_t PRER;
    __IO uint32_t WUTR;
    __IO uint32_t CALIBR;
    __IO uint32_t ALRMAR;
    __IO uint32_t ALRMBR;
    __IO uint32_t WPR;
} RTC_TypeDef;

#define GPIOA       ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB       ((GPIO_TypeDef *)GPIOB_BASE)
#define GPIOC       ((GPIO_TypeDef *)GPIOC_BASE)
#define GPIOD       ((GPIO_TypeDef *)GPIOD_BASE)
#define GPIOE       ((GPIO_TypeDef *)GPIOE_BASE)
#define GPIOF       ((GPIO_TypeDef *)GPIOF_BASE)
#define GPIOG       ((GPIO_TypeDef *)GPIOG_BASE)
#define GPIOH       ((GPIO_TypeDef *)GPIOH_BASE)
#define RCC         ((RCC_TypeDef *)RCC_BASE)
#define FLASH       ((FLASH_TypeDef *)FLASH_R_BASE)
#define PWR         ((PWR_TypeDef *)PWR_BASE)
#define TIM3        ((TIM_TypeDef *)TIM3_BASE)
#define TIM4        ((TIM_TypeDef *)TIM4_BASE)
#define I2C1        ((I2C_TypeDef *)I2C1_BASE)
#define USART1      ((USART_TypeDef *)USART1_BASE)
#define USART2      ((USART_TypeDef *)USART2_BASE)
#define USART3      ((USART_TypeDef *)USART3_BASE)
#define ADC1        ((ADC_TypeDef *)ADC1_BASE)
#define ADC_COMMON  ((ADC_Common_TypeDef *)ADC_COMMON_BASE)
#define RTC         ((RTC_TypeDef *)RTC_BASE)

static inline void gpio_mode(GPIO_TypeDef *port, uint32_t pin, uint32_t mode) {
    port->MODER = (port->MODER & ~(3UL << (pin * 2UL))) | ((mode & 3UL) << (pin * 2UL));
}

static inline void gpio_pupd(GPIO_TypeDef *port, uint32_t pin, uint32_t pupd) {
    port->PUPDR = (port->PUPDR & ~(3UL << (pin * 2UL))) | ((pupd & 3UL) << (pin * 2UL));
}

static inline void gpio_speed(GPIO_TypeDef *port, uint32_t pin, uint32_t speed) {
    port->OSPEEDR = (port->OSPEEDR & ~(3UL << (pin * 2UL))) | ((speed & 3UL) << (pin * 2UL));
}

static inline void gpio_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af) {
    uint32_t idx = pin >> 3UL;
    uint32_t shift = (pin & 7UL) * 4UL;
    port->AFR[idx] = (port->AFR[idx] & ~(0xFUL << shift)) | ((af & 0xFUL) << shift);
}

static inline void gpio_set(GPIO_TypeDef *port, uint32_t pin) {
    port->BSRR = (1UL << pin);
}

static inline void gpio_clear(GPIO_TypeDef *port, uint32_t pin) {
    port->BSRR = (1UL << (pin + 16UL));
}

static inline uint32_t gpio_read(GPIO_TypeDef *port, uint32_t pin) {
    return (port->IDR >> pin) & 1UL;
}
