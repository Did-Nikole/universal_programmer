/**
 * @file stm32f407_regs.h
 * @brief Bare-metal CMSIS-compatible register definitions for STM32F407ZET6.
 *
 * Covers Core (SCB, NVIC, SysTick), RCC, PWR, RTC, FLASH, GPIO, I2C1,
 * SDIO, DMA2, CRC, and TIM6 required by the v3.3 SD-card auto-updater.
 */

#ifndef STM32F407_REGS_H
#define STM32F407_REGS_H

#include <stdint.h>

#define __IO volatile

/* ============================================================================
 * Cortex-M4 Core Peripherals
 * ========================================================================== */

/** @brief System Control Block (SCB) register map. */
typedef struct {
    __IO uint32_t CPUID;
    __IO uint32_t ICSR;
    __IO uint32_t VTOR;
    __IO uint32_t AIRCR;
    __IO uint32_t SCR;
    __IO uint32_t CCR;
    __IO uint8_t  SHP[12];
    __IO uint32_t SHCSR;
    __IO uint32_t CFSR;
    __IO uint32_t HFSR;
    __IO uint32_t DFSR;
    __IO uint32_t MMFAR;
    __IO uint32_t BFAR;
    __IO uint32_t AFSR;
    __IO uint32_t PFR[2];
    __IO uint32_t DFR;
    __IO uint32_t ADR;
    __IO uint32_t MMFR[4];
    __IO uint32_t ISAR[5];
    uint32_t      RESERVED0[5];
    __IO uint32_t CPACR;
} SCB_Type;

/** @brief Nested Vectored Interrupt Controller (NVIC) register map. */
typedef struct {
    __IO uint32_t ISER[8];
    uint32_t      RESERVED0[24];
    __IO uint32_t ICER[8];
    uint32_t      RESERVED1[24];
    __IO uint32_t ISPR[8];
    uint32_t      RESERVED2[24];
    __IO uint32_t ICPR[8];
    uint32_t      RESERVED3[24];
    __IO uint32_t IABR[8];
    uint32_t      RESERVED4[56];
    __IO uint8_t  IP[240];
} NVIC_Type;

/** @brief SysTick timer register map. */
typedef struct {
    __IO uint32_t CTRL;
    __IO uint32_t LOAD;
    __IO uint32_t VAL;
    __IO uint32_t CALIB;
} SysTick_Type;

#define SCB     ((SCB_Type *)0xE000ED00UL)
#define NVIC    ((NVIC_Type *)0xE000E100UL)
#define SysTick ((SysTick_Type *)0xE000E010UL)

#define SCB_VTOR_TBLOFF_Msk  0xFFFFFF80UL

#define SYSTICK_CTRL_ENABLE    (1UL << 0)
#define SYSTICK_CTRL_TICKINT   (1UL << 1)
#define SYSTICK_CTRL_CLKSOURCE (1UL << 2)

/** @brief STM32F407 IRQ numbers used by the bootloader. */
#define SDIO_IRQn          49U
#define TIM6_DAC_IRQn      54U
#define DMA2_Stream3_IRQn  59U

/** @brief Enable a specific NVIC IRQ line. */
static inline void nvic_enable_irq(uint32_t irqn) {
    NVIC->ISER[irqn >> 5U] = (1UL << (irqn & 0x1FU));
}

/** @brief Disable a specific NVIC IRQ line. */
static inline void nvic_disable_irq(uint32_t irqn) {
    NVIC->ICER[irqn >> 5U] = (1UL << (irqn & 0x1FU));
}

/** @brief Clear pending state of a specific NVIC IRQ line. */
static inline void nvic_clear_pending_irq(uint32_t irqn) {
    NVIC->ICPR[irqn >> 5U] = (1UL << (irqn & 0x1FU));
}

/** @brief Set NVIC priority (4-bit priority shifted into upper nibble). */
static inline void nvic_set_priority(uint32_t irqn, uint8_t prio) {
    NVIC->IP[irqn] = (uint8_t)((prio & 0x0FU) << 4U);
}

static inline void cpu_disable_irq(void) { __asm__ volatile("cpsid i" ::: "memory"); }
static inline void cpu_enable_irq(void)  { __asm__ volatile("cpsie i" ::: "memory"); }
static inline void cpu_dsb(void)         { __asm__ volatile("dsb 0xF" ::: "memory"); }
static inline void cpu_isb(void)         { __asm__ volatile("isb 0xF" ::: "memory"); }
static inline void cpu_wfi(void)         { __asm__ volatile("wfi"); }
static inline void cpu_set_msp(uint32_t sp) { __asm__ volatile("msr msp, %0" :: "r"(sp) : "memory"); }

/* ============================================================================
 * RCC - Reset and Clock Control
 * ========================================================================== */

/** @brief RCC register map. */
typedef struct {
    __IO uint32_t CR;
    __IO uint32_t PLLCFGR;
    __IO uint32_t CFGR;
    __IO uint32_t CIR;
    __IO uint32_t AHB1RSTR;
    __IO uint32_t AHB2RSTR;
    __IO uint32_t AHB3RSTR;
    uint32_t      RESERVED0;
    __IO uint32_t APB1RSTR;
    __IO uint32_t APB2RSTR;
    uint32_t      RESERVED1[2];
    __IO uint32_t AHB1ENR;
    __IO uint32_t AHB2ENR;
    __IO uint32_t AHB3ENR;
    uint32_t      RESERVED2;
    __IO uint32_t APB1ENR;
    __IO uint32_t APB2ENR;
    uint32_t      RESERVED3[2];
    __IO uint32_t AHB1LPENR;
    __IO uint32_t AHB2LPENR;
    __IO uint32_t AHB3LPENR;
    uint32_t      RESERVED4;
    __IO uint32_t APB1LPENR;
    __IO uint32_t APB2LPENR;
    uint32_t      RESERVED5[2];
    __IO uint32_t BDCR;
    __IO uint32_t CSR;
} RCC_TypeDef;

#define RCC ((RCC_TypeDef *)0x40023800UL)

#define RCC_CR_HSION            (1UL << 0)
#define RCC_CR_HSIRDY           (1UL << 1)
#define RCC_CR_HSEON            (1UL << 16)
#define RCC_CR_HSERDY           (1UL << 17)
#define RCC_CR_PLLON            (1UL << 24)
#define RCC_CR_PLLRDY           (1UL << 25)

#define RCC_PLLCFGR_PLLSRC_HSE  (1UL << 22)

#define RCC_CFGR_SW_HSI         (0UL << 0)
#define RCC_CFGR_SW_PLL         (2UL << 0)
#define RCC_CFGR_SW_MASK        (3UL << 0)
#define RCC_CFGR_SWS_HSI        (0UL << 2)
#define RCC_CFGR_SWS_PLL        (2UL << 2)
#define RCC_CFGR_SWS_MASK       (3UL << 2)
#define RCC_CFGR_PPRE1_DIV4     (5UL << 10)
#define RCC_CFGR_PPRE2_DIV2     (4UL << 13)

#define RCC_AHB1ENR_GPIOAEN     (1UL << 0)
#define RCC_AHB1ENR_GPIOBEN     (1UL << 1)
#define RCC_AHB1ENR_GPIOCEN     (1UL << 2)
#define RCC_AHB1ENR_GPIODEN     (1UL << 3)
#define RCC_AHB1ENR_GPIOGEN     (1UL << 6)
#define RCC_AHB1ENR_CRCEN       (1UL << 12)
#define RCC_AHB1ENR_DMA2EN      (1UL << 22)

#define RCC_APB1ENR_TIM6EN      (1UL << 4)
#define RCC_APB1ENR_I2C1EN      (1UL << 21)
#define RCC_APB1ENR_PWREN       (1UL << 28)

#define RCC_APB1RSTR_TIM6RST    (1UL << 4)
#define RCC_APB1RSTR_I2C1RST    (1UL << 21)

#define RCC_APB2ENR_SDIOEN      (1UL << 11)
#define RCC_APB2RSTR_SDIORST    (1UL << 11)

#define RCC_BDCR_RTCEN          (1UL << 15)

/* ============================================================================
 * PWR & RTC (Backup Register BKP0R)
 * ========================================================================== */

/** @brief Power Control (PWR) register map. */
typedef struct {
    __IO uint32_t CR;
    __IO uint32_t CSR;
} PWR_TypeDef;

#define PWR ((PWR_TypeDef *)0x40007000UL)
#define PWR_CR_DBP (1UL << 8)
#define PWR_CR_VOS (1UL << 14)

/** @brief RTC register map (subset exposing BKP0R). */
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
    __IO uint32_t SSR;
    __IO uint32_t SHIFTR;
    __IO uint32_t TSTR;
    __IO uint32_t TSDR;
    __IO uint32_t TSSSR;
    __IO uint32_t CALR;
    __IO uint32_t TAFCR;
    __IO uint32_t ALRMASSR;
    __IO uint32_t ALRMBSSR;
    uint32_t      RESERVED0;
    __IO uint32_t BKP0R;
    __IO uint32_t BKP1R;
} RTC_TypeDef;

#define RTC ((RTC_TypeDef *)0x40002800UL)

/* ============================================================================
 * FLASH Controller
 * ========================================================================== */

/** @brief Embedded Flash interface register map. */
typedef struct {
    __IO uint32_t ACR;
    __IO uint32_t KEYR;
    __IO uint32_t OPTKEYR;
    __IO uint32_t SR;
    __IO uint32_t CR;
    __IO uint32_t OPTCR;
} FLASH_TypeDef;

#define FLASH ((FLASH_TypeDef *)0x40023C00UL)

#define FLASH_ACR_LATENCY_0WS (0UL << 0)
#define FLASH_ACR_LATENCY_5WS (5UL << 0)
#define FLASH_ACR_PRFTEN      (1UL << 8)
#define FLASH_ACR_ICEN        (1UL << 9)
#define FLASH_ACR_DCEN        (1UL << 10)
#define FLASH_ACR_ICRST       (1UL << 11)
#define FLASH_ACR_DCRST       (1UL << 12)

#define FLASH_KEY1            0x45670123UL
#define FLASH_KEY2            0xCDEF89ABUL

#define FLASH_SR_EOP          (1UL << 0)
#define FLASH_SR_OPERR        (1UL << 1)
#define FLASH_SR_WRPERR       (1UL << 4)
#define FLASH_SR_PGAERR       (1UL << 5)
#define FLASH_SR_PGPERR       (1UL << 6)
#define FLASH_SR_PGSERR       (1UL << 7)
#define FLASH_SR_BSY          (1UL << 16)
#define FLASH_SR_ERR_MASK     (FLASH_SR_OPERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR | \
                               FLASH_SR_PGPERR | FLASH_SR_PGSERR)

#define FLASH_CR_PG           (1UL << 0)
#define FLASH_CR_SER          (1UL << 1)
#define FLASH_CR_SNB_SHIFT    3U
#define FLASH_CR_SNB_MASK     (0xFUL << 3)
#define FLASH_CR_PSIZE_X32    (2UL << 8)
#define FLASH_CR_STRT         (1UL << 16)
#define FLASH_CR_LOCK         (1UL << 31)

/* ============================================================================
 * GPIO
 * ========================================================================== */

/** @brief General-Purpose I/O (GPIO) register map. */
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

#define GPIOA ((GPIO_TypeDef *)0x40020000UL)
#define GPIOB ((GPIO_TypeDef *)0x40020400UL)
#define GPIOC ((GPIO_TypeDef *)0x40020800UL)
#define GPIOD ((GPIO_TypeDef *)0x40020C00UL)
#define GPIOG ((GPIO_TypeDef *)0x40021800UL)

/* ============================================================================
 * I2C1
 * ========================================================================== */

/** @brief I2C peripheral register map. */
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
    __IO uint32_t FLTR;
} I2C_TypeDef;

#define I2C1 ((I2C_TypeDef *)0x40005400UL)

#define I2C_CR1_PE       (1UL << 0)
#define I2C_CR1_START    (1UL << 8)
#define I2C_CR1_STOP     (1UL << 9)
#define I2C_CR1_ACK      (1UL << 10)
#define I2C_CR1_SWRST    (1UL << 15)

#define I2C_SR1_SB       (1UL << 0)
#define I2C_SR1_ADDR     (1UL << 1)
#define I2C_SR1_BTF      (1UL << 2)
#define I2C_SR1_RXNE     (1UL << 6)
#define I2C_SR1_TXE      (1UL << 7)
#define I2C_SR1_BERR     (1UL << 8)
#define I2C_SR1_ARLO     (1UL << 9)
#define I2C_SR1_AF       (1UL << 10)

#define I2C_SR2_BUSY     (1UL << 1)

#define I2C_CCR_FS       (1UL << 15)

/* ============================================================================
 * SDIO & DMA2
 * ========================================================================== */

/** @brief SDIO host controller register map. */
typedef struct {
    __IO uint32_t POWER;
    __IO uint32_t CLKCR;
    __IO uint32_t ARG;
    __IO uint32_t CMD;
    __IO uint32_t RESPCMD;
    __IO uint32_t RESP1;
    __IO uint32_t RESP2;
    __IO uint32_t RESP3;
    __IO uint32_t RESP4;
    __IO uint32_t DTIMER;
    __IO uint32_t DLEN;
    __IO uint32_t DCTRL;
    __IO uint32_t DCOUNT;
    __IO uint32_t STA;
    __IO uint32_t ICR;
    __IO uint32_t MASK;
    uint32_t      RESERVED0[2];
    __IO uint32_t FIFOCNT;
    uint32_t      RESERVED1[13];
    __IO uint32_t FIFO;
} SDIO_TypeDef;

#define SDIO ((SDIO_TypeDef *)0x40012C00UL)

#define SDIO_POWER_PWRCTRL_ON   (3UL << 0)
#define SDIO_CLKCR_CLKEN        (1UL << 8)
#define SDIO_CLKCR_WIDBUS_4B    (1UL << 11)
#define SDIO_CMD_WAITRESP_SHORT (1UL << 6)
#define SDIO_CMD_WAITRESP_LONG  (3UL << 6)
#define SDIO_CMD_CPSMEN         (1UL << 10)

#define SDIO_DCTRL_DTEN         (1UL << 0)
#define SDIO_DCTRL_DTDIR_READ   (1UL << 1)
#define SDIO_DCTRL_DMAEN        (1UL << 3)
#define SDIO_DCTRL_DBLOCKSIZE_512 (9UL << 4)

#define SDIO_STA_CCRCFAIL       (1UL << 0)
#define SDIO_STA_DCRCFAIL       (1UL << 1)
#define SDIO_STA_CTIMEOUT       (1UL << 2)
#define SDIO_STA_DTIMEOUT       (1UL << 3)
#define SDIO_STA_TXUNDERR       (1UL << 4)
#define SDIO_STA_RXOVERR        (1UL << 5)
#define SDIO_STA_CMDREND        (1UL << 6)
#define SDIO_STA_CMDSENT        (1UL << 7)
#define SDIO_STA_DATAEND        (1UL << 8)
#define SDIO_STA_STBITERR       (1UL << 9)
#define SDIO_STA_DBCKEND        (1UL << 10)
#define SDIO_STA_CMDACT         (1UL << 11)
#define SDIO_STA_RXDAVL         (1UL << 21)
#define SDIO_STA_TXFIFOHE       (1UL << 14)

#define SDIO_ICR_STATIC_FLAGS   0x00C007FFUL

/** @brief DMA2 controller global status/clear registers. */
typedef struct {
    __IO uint32_t LISR;
    __IO uint32_t HISR;
    __IO uint32_t LIFCR;
    __IO uint32_t HIFCR;
} DMA_TypeDef;

/** @brief DMA2 individual stream register map. */
typedef struct {
    __IO uint32_t CR;
    __IO uint32_t NDTR;
    __IO uint32_t PAR;
    __IO uint32_t M0AR;
    __IO uint32_t M1AR;
    __IO uint32_t FCR;
} DMA_Stream_TypeDef;

#define DMA2         ((DMA_TypeDef *)0x40026400UL)
#define DMA2_Stream3 ((DMA_Stream_TypeDef *)0x40026458UL)

#define DMA_SxCR_EN           (1UL << 0)
#define DMA_SxCR_PFCTRL       (1UL << 5)
#define DMA_SxCR_DIR_P2M      (0UL << 6)
#define DMA_SxCR_MINC         (1UL << 10)
#define DMA_SxCR_PSIZE_WORD   (2UL << 11)
#define DMA_SxCR_MSIZE_WORD   (2UL << 13)
#define DMA_SxCR_PL_VHIGH     (3UL << 16)
#define DMA_SxCR_PBURST_INCR4 (1UL << 21)
#define DMA_SxCR_MBURST_INCR4 (1UL << 23)
#define DMA_SxCR_CHSEL_4      (4UL << 25)

#define DMA_SxFCR_FTH_FULL    (3UL << 0)
#define DMA_SxFCR_DMDIS       (1UL << 2)

#define DMA_LIFCR_STREAM3_ALL (0x3DUL << 22)
#define DMA_LISR_TCIF3        (1UL << 27)
#define DMA_LISR_TEIF3        (1UL << 25)

/* ============================================================================
 * CRC & TIM6
 * ========================================================================== */

/** @brief Hardware CRC32 peripheral register map. */
typedef struct {
    __IO uint32_t DR;
    __IO uint32_t IDR;
    __IO uint32_t CR;
} CRC_TypeDef;

#define CRC ((CRC_TypeDef *)0x40023000UL)
#define CRC_CR_RESET (1UL << 0)

/** @brief Basic Timer TIM6 register map. */
typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    uint32_t      RESERVED0;
    __IO uint32_t DIER;
    __IO uint32_t SR;
    __IO uint32_t EGR;
    uint32_t      RESERVED1[3];
    __IO uint32_t CNT;
    __IO uint32_t PSC;
    __IO uint32_t ARR;
} TIM_TypeDef;

#define TIM6 ((TIM_TypeDef *)0x40001000UL)
#define TIM_CR1_CEN  (1UL << 0)
#define TIM_DIER_UIE (1UL << 0)
#define TIM_SR_UIF   (1UL << 0)
#define TIM_EGR_UG   (1UL << 0)

#endif /* STM32F407_REGS_H */
