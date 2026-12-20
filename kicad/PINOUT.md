# Universal Programmer — STM32F405RGT6 (LQFP64) Pinout

| Subsystem | Signal | STM32 Pin | Alternate Function / Notes |
| :--- | :--- | :---: | :--- |
| **Power & Clocks** | `VBAT` | Pin 1 | CR2032 coin-cell backup battery |
| | `OSC32_IN` / `OSC32_OUT` | `PC14` / `PC15` | 32.768 kHz LSE crystal (RTC) |
| | `OSC_IN` / `OSC_OUT` | `PH0` / `PH1` | 16 MHz HSE crystal (`3225` SMD; USB + 168 MHz PLL) |
| | `NRST` | Pin 7 | 100 nF to GND |
| | `BOOT0` | Pin 60 | 10 kΩ pull-down to GND (+ DFU pad) |
| | `VCAP_1` / `VCAP_2` | Pin 31 / 47 | 2.2 µF X7R ceramic caps to GND |
| **Probe Debug** | `PROBE_SWDIO` / `PROBE_SWCLK` / `NRST` | `PA13` / `PA14` / `NRST` | 5-pin 2.54 mm Nucleo CN4 SWD header (`J2`, `stm32_swd:1x5_STM32_SWD_P2.54mm`) |
| **USB-FS OTG** | `USB_D-` / `USB_D+` | `PA11` / `PA12` | `OTG_FS_DM` / `OTG_FS_DP` via `USBLC6-2P6` (`USB_CON_D-` / `USB_CON_D+`) |
| **microSD (4-bit SDIO)** | `SD_D0` – `SD_D3` | `PC8`–`PC11` | `SDIO_D0`..`D3` via `EMIF06-MSD02N16` (`U13`) |
| | `SD_CK` / `SD_CMD` | `PC12` / `PD2` | `SDIO_CK` / `SDIO_CMD` via `EMIF06-MSD02N16` (`U13`) |
| | `SD_CD_N` | `PB15` | Card-detect switch (active-low, ESD via `U13`) |
| **OLED + Boot EEPROM (`I2C1`)** | `OLED_SCL` / `OLED_SDA` | `PB6` / `PB7` | `I2C1_SCL` / `I2C1_SDA` (4.7 kΩ pull-ups; OLED `0x3C` + `U16` `24LC16` EEPROM `0x50`–`0x57`) |
| **EC11 Encoder** | `ENC_A` / `ENC_B` | `PA6` / `PA7` | `TIM3_CH1` / `TIM3_CH2` quadrature + RC debounce |
| | `ENC_SW_N` | `PB0` | Menu select click (active-low + RC debounce) |
| **PROG Button** | `PROG_BTN_N` | `PB1` | Dedicated 2 s hold-to-program switch (active-low) |
| **WS2812B LED** | `WS2812_DIN` | `PB2` | `BOOT1` pin; inline-ASM GPIO → `330 Ω` → `WS2812B` (3.3 V direct, consistent with `stm32_som_v3.3`) |
| **Piezo Buzzer** | `BUZZER_PWM` | `PB8` | `TIM4_CH3` → `2N7002` low-side driver |
| **SWD / JTAG / SPI / I²C** | `TGT_SWCLK_TCK` / `_DIR` | `PA5` / `PC0` | `SN74LXC1T45` (3.3 V ↔ `VREF`) — also `SPI SCK` / `I2C SCL` |
| | `TGT_SWDIO_TMS` / `_DIR` | `PA4` / `PC1` | `SN74LXC1T45` (3.3 V ↔ `VREF`) — also `SPI CS_N` / `I2C SDA` |
| | `TGT_TDI` / `_DIR` | `PC2` / `PC3` | `SN74LXC1T45` (3.3 V ↔ `VREF`) — also `SPI MOSI` |
| | `TGT_TDO_SWO` | `PC4` | `SN74LXC1T45` (fixed `VREF` → 3.3 V) — also `SPI MISO` |
| | `TGT_NRST_OUT` / `_IN` | `PC5` / `PB13` | Open-drain `2N7002` out + `SN74LXC1T45` sense in (`AVR ISP RESET`) |
| | `I2C_PU_EN` | `PB9` | Enables `Q5` (`2N7002`) + `Q6`/`Q7` (`AO3401A`) switchable 4.7 kΩ `SCL`/`SDA` pull-ups (`R32` 10 kΩ pull-down, `R40` 100 kΩ gate pull-up) |
| **UPDI + 12 V HV** | `UPDI_TX` / `UPDI_RX` | `PA2` / `PA3` | `USART2_TX` / `USART2_RX` (1 kΩ echo loop) |
| | `UPDI_DIR` | `PB14` | `SN74LXC1T45` (3.3 V ↔ `VREF`) |
| | `HV_BOOST_EN` | `PB12` | `MT3608` 5 V → 12 V enable (10 kΩ pull-down) |
| | `HV_PULSE_EN` | `PB10` | `DG419LDY` SPDT + `AO3401A` 12 V inject (10 kΩ pull-down) |
| **ADC Sense** | `VREF_SENSE` | `PA0` | `ADC1_IN0` (100 kΩ / 100 kΩ divider from `TGT_VREF`) |
| | `HV_12V_SENSE` | `PA1` | `ADC1_IN1` (100 kΩ / 22 kΩ divider from `+12V_HV`) |
| **Wi-Fi Header (`J7`, Optional)** | `WIFI_TX` / `WIFI_RX` | `PA9` / `PA10` | `USART1_TX` / `USART1_RX` (921.6 kbps – 2 Mbps companion link) |
| | `WIFI_EN` / `WIFI_IO0` / `WIFI_RTS` | `PC6` / `PC7` / `PA8` | Module enable/reset, boot/IRQ, and flow-control handshake |
| **DUT Power (Optional DNP)** | `DUT_PWR_EN` | `PE0` | Active-high enable for `U17` (`TPS63000`) & `U19` (`AP2171W`), `R35` 10 kΩ pull-down |
| | `DUT_PWR_FAULT_N` | `PE1` | Active-low overcurrent `/FLG` from `U19` (`AP2171W`), `R36` 10 kΩ pull-up |
| | `MCP4018` (`0x2F`) | `PB6` / `PB7` | Shares `I2C1` (`OLED_SCL`/`OLED_SDA`) to adjust `U17` output `1.26 V – 5.05 V` |
| **SPI PSRAM (Optional DNP)** | `PSRAM_SCK` / `PSRAM_CS_N` | `PE2` / `PE4` | `SPI4_SCK` (AF5) / `~CE` (`R37` 10 kΩ pull-up) for `U21` `ESP-PSRAM64H` (8 MB SOIC-8) |
| | `PSRAM_MISO` / `PSRAM_MOSI` | `PE5` / `PE6` | `SPI4_MISO` / `SPI4_MOSI` (AF5; `SIO2`/`SIO3` pulled up via `R38`/`R39`) |
