# Universal Programmer — STM32F429ZIT6 (LQFP144) & STM32F429VGT6 Pinout

*(Where `STM32F429ZI` differs from legacy `F405RG`/`F429VG` to free `USB_OTG_HS` and `ETH_RMII`, both are listed as **`F429ZI`** / *(legacy)*.)*

| Subsystem | Signal | STM32 Pin | Alternate Function / Notes |
| :--- | :--- | :---: | :--- |
| **Power & Clocks** | `VBAT` | Pin 6 | Rechargeable Seiko `MS621FE` (5.5 mAh) trickle-charged from `+3V3` via `D2` (`BAT54WS`) + `R60` (`1 kΩ`) |
| | `OSC32_IN` / `OSC32_OUT` | `PC14` / `PC15` | 32.768 kHz LSE crystal (RTC) |
| | `OSC_IN` / `OSC_OUT` | `PH0` / `PH1` | 16 MHz HSE crystal (`3225` SMD; USB + 168 MHz PLL) |
| | `NRST` | Pin 7 | 100 nF to GND |
| | `BOOT0` | Pin 60 | 10 kΩ pull-down to GND (+ DFU pad) |
| | `VCAP_1` / `VCAP_2` | Pin 31 / 47 | 2.2 µF X7R ceramic caps to GND |
| **Probe Debug** | `PROBE_SWDIO` / `PROBE_SWCLK` / `NRST` | `PA13` / `PA14` / `NRST` | 5-pin 2.54 mm Nucleo CN4 SWD header (`J2`, `stm32_swd:1x5_STM32_SWD_P2.54mm`) |
| **USB-FS OTG** | `USB_D-` / `USB_D+` | `PA11` / `PA12` | `OTG_FS_DM` / `OTG_FS_DP` via `USBLC6-2P6` (`USB_CON_D-` / `USB_CON_D+`) |
| **microSD (4-bit SDIO)** | `SD_D0` – `SD_D3` | `PC8`–`PC11` | `SDIO_D0`..`D3` via `EMIF06-MSD02N16` (`U13`) |
| | `SD_CK` / `SD_CMD` | `PC12` / `PD2` | `SDIO_CK` / `SDIO_CMD` via `EMIF06-MSD02N16` (`U13`) |
| | `SD_CD_N` | **`PD3`** *(legacy `PB15`)* | Card-detect switch (active-low, ESD via `U7`/`U13`; frees `PB15` `OTG_HS_DP`) |
| **OLED + Boot EEPROM (`I2C1`)** | `I2C_SCL` / `I2C_SDA` | `PB6` / `PB7` | `I2C1_SCL` / `I2C1_SDA` (4.7 kΩ pull-ups; OLED `0x3C` + `U8` `24LC16` EEPROM `0x50`–`0x57`) |
| **EC11 Encoder** | `ENC_A` / `ENC_B` | `PA6` / **`PB5`** *(legacy `PA7`)* | `TIM3_CH1` / `TIM3_CH2` (AF2) quadrature + RC debounce (frees `PA7` `ETH_RMII_CRS_DV`) |
| | `ENC_SW_N` | `PB0` | Menu select click (active-low + RC debounce) |
| **PROG Button** | `PROG_BTN_N` | `PB1` | Dedicated 2 s hold-to-program switch (active-low) |
| **WS2812B LED** | `WS2812_DIN` | `PB2` | `BOOT1` pin; inline-ASM GPIO → `330 Ω` → `WS2812B` (3.3 V direct, consistent with `stm32_som_v3.3`) |
| **Piezo Buzzer** | `BUZZER_PWM` | `PB8` | `TIM4_CH3` → `2N7002` low-side driver |
| **SWD / JTAG / SPI / I²C** | `TGT_SWCLK_TCK` / `_DIR` | `PA5` / `PC0` | `SN74LXC1T45` (3.3 V ↔ `VREF`) — also `SPI SCK` / `I2C SCL` |
| | `TGT_SWDIO_TMS` / `_DIR` | `PA4` / **`PF6`** *(legacy `PC1`)* | `SN74LXC1T45` (3.3 V ↔ `VREF`) — also `SPI CS_N` / `I2C SDA` (frees `PC1` `ETH_MDC`) |
| | `TGT_TDI` / `_DIR` | `PC2` / `PC3` | `SN74LXC1T45` (3.3 V ↔ `VREF`) — also `SPI MOSI` |
| | `TGT_TDO_SWO` | **`PF7`** *(legacy `PC4`)* | `SN74LXC1T45` (fixed `VREF` → 3.3 V) — also `SPI MISO` (frees `PC4` `ETH_RMII_RXD0`) |
| | `TGT_NRST_OUT` / `_IN` | **`PF8`** *(legacy `PC5`)* / `PB13` | Open-drain `2N7002` out + `SN74LXC1T45` sense in (frees `PC5` `ETH_RMII_RXD1`) |
| | `I2C_PU_EN` | `PB9` | Enables `Q5` (`2N7002`) + `Q6`/`Q7` (`AO3401A`) switchable 4.7 kΩ `SCL`/`SDA` pull-ups (`R32` 10 kΩ pull-down, `R40` 100 kΩ gate pull-up) |
| **UPDI + 12 V HV** | `UPDI_TX` / `UPDI_RX` | **`PD8` / `PD9`** *(legacy `PA2`/`PA3`)* | `USART3_TX` / `USART3_RX` (AF7, 1 kΩ echo loop; frees `PA2` `ETH_MDIO` & `PA3` `ADC1_IN3`) |
| | `UPDI_DIR` | **`PD10`** *(legacy `PB14`)* | `SN74LXC1T45` (3.3 V ↔ `VREF`; frees `PB14` `OTG_HS_DM`) |
| | `HV_BOOST_EN` | `PB12` | 12 V HV high-side enable (10 kΩ pull-down) |
| | `HV_PULSE_EN` | `PB10` | `DG419LDY` SPDT + `AO3401A` 12 V inject (10 kΩ pull-down) |
| **Jig Trigger & Detect** | `EXT_TRIG_N` | **`PF9`** | Active-low production jig micro-switch trigger (`J11.7` / `J12.6`, `10 kΩ` pull-up + `1 kΩ`/`100 nF` RC; SW-enabled + 500 ms hold) |
| | `TGT_DETECT_N` | **`PF10`** | Active-low GND-sense cable/jig presence detect (`J11.9` `GNDDetect` / `J12.4`, `10 kΩ` pull-up + `1 kΩ`/`100 nF` RC) |
| **ADC Sense** | `VREF_SENSE` | `PA0` | `ADC1_IN0` (100 kΩ / 100 kΩ divider from `TGT_VREF`) |
| | `HV_12V_SENSE` | **`PA3`** *(legacy `PA1`)* | `ADC1_IN3` (100 kΩ / 22 kΩ divider from `+12V_HV`; frees `PA1` `ETH_RMII_REF_CLK`) |
| **10/100 RMII Ethernet (`LAN8742A` + `HR911105A`)** | `ETH_REF_CLK` / `ETH_MDIO` / `ETH_MDC` | **`PA1` / `PA2` / `PC1`** | `AF11` (`50 MHz` from `LAN8742A` `REFCLKO` via `33 Ω`, `1.5 kΩ` `MDIO` pull-up) |
| | `ETH_CRS_DV` / `ETH_RXD0` / `ETH_RXD1` | **`PA7` / `PC4` / `PC5`** | `AF11` RMII RX data & carrier sense |
| | `ETH_TX_EN` / `ETH_TXD0` / `ETH_TXD1` | **`PB11` / `PG13` / `PG14`** | `AF11` RMII TX data (`33 Ω` series damping) |
| | `ETH_NRST` | **`PA8`** | Active-low `LAN8742A` hardware reset (`10 kΩ` pull-up + `100 nF`) |
| **Reserved Free Expansion (`F429ZI`)** | `USB_OTG_HS` (FS PHY) | **`PB14` / `PB15`** | Reserved N/C (`OTG_HS_DM` / `OTG_HS_DP`) for future second USB expansion |
| | Spare GPIOs (freed from Wi-Fi) | **`PA9, PA10, PC6, PC7`** | Free (`USART1` / general expansion) |
| **DUT Power (Optional DNP)** | `DUT_PWR_EN` | `PE0` | Active-high enable for `U17` (`TPS63000`) & `U19` (`AP2171W`), `R35` 10 kΩ pull-down |
| | `DUT_PWR_FAULT_N` | `PE1` | Active-low overcurrent `/FLG` from `U19` (`AP2171W`), `R36` 10 kΩ pull-up |
| | `MCP4018` (`0x2F`) | `PB6` / `PB7` | Shares `I2C1` (`I2C_SCL`/`I2C_SDA`) to adjust `U17` output `1.26 V – 5.05 V` |
| **SPI PSRAM (Optional DNP)** | `PSRAM_SCK` / `PSRAM_CS_N` | `PE2` / `PE4` | `SPI4_SCK` (AF5) / `~CE` (`R37` 10 kΩ pull-up) for `U21` `ESP-PSRAM64H` (8 MB SOIC-8) |
| | `PSRAM_MISO` / `PSRAM_MOSI` | `PE5` / `PE6` | `SPI4_MISO` / `SPI4_MOSI` (AF5; `SIO2`/`SIO3` pulled up via `R38`/`R39`) |
