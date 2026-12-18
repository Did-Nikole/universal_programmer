/**
 * @file startup.c
 * @brief Minimal Cortex-M4 vector table and Reset_Handler for STM32F407ZET6.
 */

#include <stdint.h>
#include "stm32f407_regs.h"
#include "clock.h"

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern int main(void);

void Reset_Handler(void);
void Default_Handler(void);
void SysTick_Handler(void) __attribute__((weak, alias("Default_Handler")));
void TIM6_DAC_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
void SDIO_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
void DMA2_Stream3_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));

/** @brief Default catch-all exception handler. */
void Default_Handler(void)
{
    while (1) {
        cpu_wfi();
    }
}

/** @brief System entry point: initializes .data/.RamFunc, .bss, FPU, and calls main(). */
void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) {
        *dst++ = *src++;
    }

    dst = &_sbss;
    while (dst < &_ebss) {
        *dst++ = 0UL;
    }

    /* Enable Cortex-M4 FPU (CP10 and CP11 full access). */
    SCB->CPACR |= (0xFUL << 20);
    cpu_dsb();
    cpu_isb();

    (void)main();
    while (1) {
        cpu_wfi();
    }
}

/** @brief STM32F407ZET6 vector table (16 core + 82 peripheral IRQ entries = 98 words). */
__attribute__((section(".isr_vector"), used))
void (*const g_pfnVectors[98])(void) = {
    (void (*)(void))(&_estack), /*  0: Initial MSP */
    Reset_Handler,              /*  1: Reset */
    Default_Handler,            /*  2: NMI */
    Default_Handler,            /*  3: HardFault */
    Default_Handler,            /*  4: MemManage */
    Default_Handler,            /*  5: BusFault */
    Default_Handler,            /*  6: UsageFault */
    0, 0, 0, 0,                 /*  7..10: Reserved */
    Default_Handler,            /* 11: SVCall */
    Default_Handler,            /* 12: DebugMonitor */
    0,                          /* 13: Reserved */
    Default_Handler,            /* 14: PendSV */
    SysTick_Handler,            /* 15: SysTick */
    /* External IRQs 0..81 (index = 16 + IRQn) */
    [16 ... 64]              = Default_Handler,
    [16 + SDIO_IRQn]         = SDIO_IRQHandler,         /* 65 */
    [66 ... 69]              = Default_Handler,
    [16 + TIM6_DAC_IRQn]     = TIM6_DAC_IRQHandler,     /* 70 */
    [71 ... 74]              = Default_Handler,
    [16 + DMA2_Stream3_IRQn] = DMA2_Stream3_IRQHandler, /* 75 */
    [76 ... 97]              = Default_Handler,
};
