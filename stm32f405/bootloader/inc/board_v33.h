/**
 * @file board_v33.h
 * @brief Hardware pinout and clock constants for Universal Programmer
 *        (STM32F405RGT6 / STM32F407VGT6 / STM32F429VGT6).
 */

#ifndef BOARD_V33_H
#define BOARD_V33_H

#include "stm32f407_regs.h"

/** @brief External crystal frequency (8 MHz HSE on PH0/PH1). */
#define BOARD_HSE_HZ        8000000UL
/** @brief PLL M divider (8 MHz / 4 = 2 MHz VCO input). */
#define BOARD_PLL_M         4UL
/** @brief Target SYSCLK frequency (168 MHz via PLLM=4, PLLN=168, PLLP=2). */
#define BOARD_SYSCLK_HZ     168000000UL
/** @brief APB1 peripheral clock (42 MHz; TIM6 clock = 84 MHz). */
#define BOARD_APB1_HZ       42000000UL
/** @brief APB2 peripheral clock (84 MHz). */
#define BOARD_APB2_HZ       84000000UL
/** @brief SDIO / USB 48 MHz PLL48CLK (336 MHz / PLLQ=7). */
#define BOARD_PLL48_HZ      48000000UL

/** @brief Status WS2812B LED on PB2 (BOOT1 pin, 330R -> WS2812B DIN @ 3.3V). */
#define STATUS_LED_PORT     GPIOB
#define STATUS_LED_PIN_NUM  2U
#define STATUS_LED_MASK     (1UL << STATUS_LED_PIN_NUM)

/** @brief I2C1 bus on PB6 (SCL) and PB7 (SDA), AF4 (24LC16 @ 0x50..0x57 + OLED @ 0x3C). */
#define EEPROM_I2C_PORT     GPIOB
#define EEPROM_SCL_PIN      6U
#define EEPROM_SDA_PIN      7U
#define EEPROM_I2C_AF       4U

/** @brief Mechanical microSD Card-Detect on PB15 (active low, ESD via EMIF06-MSD02N16). */
#define SD_CD_PORT          GPIOB
#define SD_CD_RCC_AHB1ENR   RCC_AHB1ENR_GPIOBEN
#define SD_CD_PIN_NUM       15U
#define SD_CD_MASK          (1UL << SD_CD_PIN_NUM)

/** @brief 4-bit SDIO lines on PC8..PC12 and PD2 (AF12). */
#define SDIO_AF             12U

#endif /* BOARD_V33_H */
