# Universal Programmer — Verified Bill of Materials (BOM)

Active KiCad 9 projects pass ERC with **0 errors**, have **100% 3D model coverage**, and use genuine KiCad 9 manufacturer footprints (PCBs left **unrouted** for manual layout):
- [universal_programmer_stm32f429zi.kicad_sch](file:///home/nikole/universal_programmer/kicad/stm32f429zi/universal_programmer_stm32f429zi.kicad_sch) — **Top Main + Break-Away Front Panel Board** (`STM32F429ZIT6` LQFP144 + `IS61WV5128FBLL-10BLI` 512 KB FMC SRAM + standalone USB-C & local `AP2112K-3.3` LDO + `B.Cu` stacking sockets `J10`/`J11`, 4-layer JLCPCB `JLC04161H-7628`, 6-sheet hierarchy)
- [universal_programmer_psu.kicad_sch](file:///home/nikole/universal_programmer/kicad/stm32f429zi_psu/universal_programmer_psu.kicad_sch) — **Bottom PSU Board** (`12 VDC` `5.5×2.1 mm` barrel jack → `TPS54302` `5.08 V / 3 A` buck + `SS34` OR-ing + 12 V HV UPDI switch/sense + DNP programmable DUT supply + `F.Cu` stacking headers `J2`/`J3`, 2-layer `100 × 80 mm`, 3-sheet hierarchy)
- [universal_programmer_stm32f429vg.kicad_sch](file:///home/nikole/universal_programmer/kicad/stm32f429vg/universal_programmer_stm32f429vg.kicad_sch) — `STM32F429VGT6` (LQFP100, 1 MB Flash, 256 KB RAM, 6-sheet hierarchy)

## Key ICs, Connectors & Electromechanical Parts

| Ref | Qty | Value / MPN | Manufacturer | KiCad 9 Footprint | Notes / Verification |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `U1` | 1 | `STM32F429ZIT6` *(429zi)* / `STM32F429VGT6` *(429vg)* | STMicroelectronics | `LQFP-144_20x20mm_P0.5mm` *(429zi)* / `LQFP-100_14x14mm_P0.5mm` *(429vg)* | Identical active peripheral pinout; `429zi` adds 30-pin FMC parallel SRAM bus (`PF0..5, PF12..15, PG0..5, PD0..1, PD4..5, PD7, PD11..15, PE7..10`) |
| `U12` *(429zi)* | 1 | `IS61WV5128FBLL-10BLI` | ISSI | `Package_BGA:Alliance_TFBGA-36_6x8mm_Layout6x8_P0.75mm` | 512K×8 (512 KB) 10 ns 3.3 V parallel async SRAM on FMC Bank 1 (`0x60000000`, 36-ball mini-BGA 6×8 mm, 0.75 mm pitch) |
| `U2` | 1 | `USBLC6-2SC6` | STMicroelectronics | `Package_TO_SOT_SMD:SOT-23-6` | USB 2.0 ESD protection |
| `U3` | 1 | `AP2112K-3.3TRG1` | Diodes Inc. | `Package_TO_SOT_SMD:SOT-23-5` | 600 mA 3.3 V LDO |
| `U5`–`U10` | 6 | `SN74LXC1T45DBVR` | Texas Instruments | `Package_TO_SOT_SMD:SOT-23-6` | 1.1 V–5.5 V dual-supply level shifters (SWD/JTAG/UPDI/SPI/I²C) |
| `U11` | 1 | `MT3608` | Aerosemi | `Package_TO_SOT_SMD:SOT-23-6` | 5 V → 12.06 V boost (`R22=191k`, `R23=10k`) |
| `U12` | 1 | **`DG419DY-T1-E3`** | Vishay Siliconix | `Package_SO:SOIC-8_3.9x4.9mm_P1.27mm` | 44 V rated SPDT HV switch with 3.3 V logic (`VL`) |
| `U7` *(429zi)* / `U13` *(429vg)* | 1 | `EMIF06-MSD02N16` | STMicroelectronics | `st_emif:MICROQFN16_1P25X3P55X0P4_STM` | 6-line microSD EMI filter + ESD + integrated 90 kΩ pull-ups (ST/DigiKey official `3.5×1.2 mm` uQFN-16 footprint + `.step` 3D model, mechanical CD per Figure 9) |
| `U16` | 1 | `24LC16BT-I/OT` | Microchip | `Package_TO_SOT_SMD:SOT-23-5` | 16 Kbit (2 KB) SOT-23-5 I²C EEPROM on `I2C1` (`PB6`/`PB7`, `0x50`–`0x57`) for `firmware.upd` SD bootflasher version & state tracking |
| `Q1,Q2,Q4,Q5` | 4 | `2N7002` | onsemi / Nexperia | `Package_TO_SOT_SMD:SOT-23` | 60 V N-MOSFET (Buzzer, open-drain `nSRST`, HV gate drive, `Q5` I²C pull-up gate driver) |
| `Q3,Q6,Q7` | 3 | `AO3401A` | Alpha & Omega | `Package_TO_SOT_SMD:SOT-23` | -30 V P-MOSFET (12 V high-side switch + `Q6`/`Q7` switchable I²C `SCL`/`SDA` pull-up FETs) |
| `D1` | 1 | `WS2812B` | Worldsemi | `LED_SMD:LED_WS2812B_PLCC4_5.0x5.0mm_P3.2mm` | Powered directly from `+3V3`, driven from `PB12` via `R15` (330 Ω) — no level shifter needed |
| `D2` | 1 | `SS14` | onsemi / Vishay | `Diode_SMD:D_SMA` | 40 V 1 A Schottky boost rectifier |
| `D4,D5` *(429zi)* | 2 | `SS34` | onsemi / Vishay | `Diode_SMD:D_SMB` | 40 V 3 A Schottky OR-ing diodes (prevent USB-C ↔ 5 V barrel jack back-feed + reverse-polarity protection) |
| `L1` | 1 | `22uH` (≥1 A, shielded) | TDK / Murata / Coilcraft | `Inductor_SMD:L_1210_3225Metric` | Boost inductor for `MT3608` |
| `F1` | 1 | `500mA` PTC Polyfuse | Littelfuse / Bourns | `Fuse:Fuse_1206_3216Metric` | USB VBUS overcurrent protection |
| `J1` | 1 | `USB4105-GF-A` | GCT | `Connector_USB:USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal` | 16-pin USB-C 2.0 receptacle |
| `J2` | 1 | `1x5_STM32_SWD_P2.54mm` (1×5 2.54 mm) | Generic | `Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical` | Probe internal SWD flash header (Nucleo CN4: `+3V3`, `SWCLK`, `GND`, `SWDIO`, `NRST`) |
| `J3` | 1 | `104031-0811` | Molex | `Connector_Card:microSD_HC_Molex_104031-0811` | Push-pull microSD slot with card-detect (`11.95 × 11.40 × 1.42 mm`) |
| `J8` *(429zi)* / `H1` | 1 | `TE 2-1734839-4` (24-pin 0.5 mm FPC) + `OLED_2.42in_SSD1309_Bezel_Mount` | TE Connectivity / Generic | `Connector_FFC-FPC:TE_2-1734839-4_1x24-1MP_P0.5mm_Horizontal` (`B.Cu`) + `oled_242:OLED_2.42in_SSD1309_Bezel_Mount` (`F.Cu`) | Bare 2.42" `GME12864-103` SSD1309 OLED (I²C `0x3C`) mounted directly on break-away front panel with 4× twist-lock slots, `20.0 × 2.5 mm` `Edge.Cuts` ribbon slot, and rear `U19` (`MT3608` + `L3` 22 µH + `D3` `SS14`, 12.6 V panel boost) + RC `RES#` |
| `J5` | 1 | 2×5 1.27 mm ARM Header | Samtec / Amphenol | `Connector_PinHeader_1.27mm:PinHeader_2x05_P1.27mm_Vertical_SMD` | Standard 10-pin ARM Cortex SWD/JTAG/SPI/I²C |
| `J6` | 1 | 1×6 2.54 mm Header | Generic | `Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical` | Dedicated UPDI + 12 V HV target header |
| `J7` | 1 | 1×8 2.54 mm Header *(Optional)* | Generic | `Connector_PinHeader_2.54mm:PinHeader_1x08_P2.54mm_Vertical` | Optional ESP32 / STM Wi-Fi daughterboard header (`+5V`, `+3V3`, `GND`, `USART1`, `EN`, `IO0`, `RTS`) |
| `J5`, `J9` *(429zi)* / `J8`, `J9` *(429vg)* | 2 | `TE 1-84952-0` (10-pin 1.0 mm FFC) | TE Connectivity | `Connector_FFC-FPC:TE_1-84952-0_1x10-1MP_P1.0mm_Horizontal` | 10-pin 1.0 mm FFC interconnect between Mainboard and Break-Away Front Panel (`J9` reversed `1 ↔ 10` for straight V-score traces & Type-A FFC cable) |
| `U1` *(psu)* | 1 | `TPS54302DDCR` | Texas Instruments | `Package_TO_SOT_SMD:SOT-23-6` | 12 VDC → 5.08 V / 3 A synchronous buck converter (`L1` = `Coilcraft XAL7030-103` 10 µH shielded, `R3=100k 1%`, `R4=13.3k 1%`, `C5=75 pF`) |
| `J1` *(psu)* | 1 | `DC-005` / `PJ-102AH` (`5.5×2.1 mm`, center-positive, 12 VDC / 3 A) | CUI / Generic | `Connector_BarrelJack:BarrelJack_Horizontal` | 12 VDC external power input on Bottom PSU Board (`F1` 3 A PTC + `D1` `SS34` reverse-polarity protection) |
| `J2`/`J10`, `J3`/`J11` | 2 pairs | `2×6` (`J_PWR`) & `2×5` (`J_CTRL`) 2.54 mm Stacking Headers/Sockets | Generic | `PinHeader_2x06/2x05_P2.54mm_Vertical` (`F.Cu` PSU) ↔ `PinSocket_2x06/2x05_P2.54mm_Vertical` (`B.Cu` Main) | Physically separated inter-board stacking interconnect: `J_PWR` at `(38.1, 30.48)` (`+5V`, `GND`, `TGT_VREF`, `HV_UPDI`, `+12V`) and `J_CTRL` at `(106.68, 55.88)` (3.3 V LV control & I²C) |
| `SW1` | 1 | `EC11E15244G1` | Alps Alpine | `Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm` | Rotary push-encoder (Front Panel, menu navigate & select only) |
| `SW2` | 1 | `TL3342F160QG` | E-Switch | `Button_Switch_SMD:SW_SPST_TL3342` | Dedicated tactile `PROG` (2 s hold) button (Front Panel) |
| `SW3`, `SW4` | 2 | `RS-282G05A3` (SMD) | C&K | `Button_Switch_SMD:SW_SPST_CK_RS282G05A3` | On-board `RST` (`MCU_NRST`) and `BOOT0` (`MCU_BOOT0`) buttons (Mainboard) |
| `BT1` | 1 | `3034` | Keystone Electronics | `Battery:BatteryHolder_Keystone_3034_1x20mm` | SMD CR2032 coin-cell holder (`VBAT` RTC) |
| `BZ1` | 1 | 12×9.5 mm 3.3 V Piezo | Murata / PUI Audio | `Buzzer_Beeper:Buzzer_12x9.5RM7.6` | Batch PASS/FAIL audio buzzer |
| `Y1` | 1 | `16.000 MHz` (18 pF) | Abracon / ECS | `Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm` | 16 MHz HSE crystal (hand-solderable 3225 SMD; all passives ≥0603) |
| `Y2` | 1 | `32.768 kHz` (12.5 pF) | Abracon / Epson | `Crystal:Crystal_SMD_3215-2Pin_3.2x1.5mm` | LSE crystal for battery-backed RTC |

## Passives (All Standard 0603 SMD, except `C21` 0805 25 V)
- **Resistors (28× 0603)**: `R1,R2` (5.1k), `R3,R11–R14,R23,R24,R28,R29,R32` (10k), `R9,R10,R30,R31` (4.7k), `R15` (330R), `R16–R18` (33R), `R19,R20,R25,R40` (100k), `R21` (1k), `R22` (191k 1%), `R26` (22k 1%), `R27` (150R). *(SDIO pull-ups `R4`–`R8` removed — handled internally by `U13` `EMIF06-MSD02N16`; `R30`/`R31` are switched via `Q5`–`Q7` + `R40`.)*
- **Capacitors (22× 0603, 1× 0805)**: `C1,C2,C20` (10 µF), `C21` (10 µF 25 V 0805), `C3,C4` (18 pF), `C5,C6` (12 pF), `C7,C8` (2.2 µF X7R `VCAP`), `C9–C13,C18,C19,C22,C23` (100 nF), `C14–C17` (10 nF).

## Optional DNP Programmable DUT Power Supply (1.26 V – 5.05 V, Excluded from BOM by Default)

| Ref | Qty | MPN / Value | Manufacturer | KiCad 9 Footprint | Role (`DNP`) |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `U17` | 1 | `TPS63000DRCR` | Texas Instruments | `Package_SON:Texas_DRC0010J_ThermalVias` | 1.8–5.5 V → 1.2–5.5 V synchronous buck-boost (`DNP`) |
| `U18` | 1 | `MCP4018T-503E/LT` | Microchip | `Package_TO_SOT_SMD:SOT-363_SC-70-6` | 50 kΩ 128-step I²C rheostat (`0x2F` on `I2C1`, `DNP`) |
| `U19` | 1 | `AP2171WG-7` | Diodes Inc. | `Package_TO_SOT_SMD:SOT-23-5` | Active-high current-limited load switch + `/FLG` (`DNP`) |
| `U20` | 1 | `LM66100DCKR` | Texas Instruments | `Package_TO_SOT_SMD:SOT-363_SC-70-6` | Ideal diode blocking external `TGT_VREF` back-power (`DNP`) |
| `L2` | 1 | `2.2 µH` | Wurth / TDK | `Inductor_SMD:L_1210_3225Metric` | Buck-boost inductor (`DNP`) |
| `C24,C25` | 2 | `10 µF` (0805) | Murata / Samsung | `Capacitor_SMD:C_0805_2012Metric` | Buck-boost input/output bulk capacitors (`DNP`) |
| `C26` | 1 | `100 nF` (0603) | Murata / Samsung | `Capacitor_SMD:C_0603_1608Metric` | `U18` `+3V3` decoupling (`DNP`) |
| `R33–R36` | 4 | `91k`, `10k`×3 (0603) | Yageo / Vishay | `Resistor_SMD:R_0603_1608Metric` | Feedback divider + `DUT_PWR_EN` pull-down + `/FLG` pull-up (`DNP`) |

## Optional DNP 8 MB SPI PSRAM Scratch Buffer (`SPI4`, Excluded from BOM by Default)

| Ref | Qty | MPN / Value | Manufacturer | KiCad 9 Footprint | Role (`DNP`) |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `U21` | 1 | `ESP-PSRAM64H` (Adafruit 4677) | Espressif | `Package_SO:SOIC-8_3.9x4.9mm_P1.27mm` | 64 Mbit (8 MB) 3.3 V SPI PSRAM on `SPI4` (`PE2`/`PE4`/`PE5`/`PE6`, `DNP`; pin-compatible with `APS6404L`/`23LC1024`/`IS62WVS5128`) |
| `C27` | 1 | `100 nF` (0603) | Murata / Samsung | `Capacitor_SMD:C_0603_1608Metric` | `U21` `+3V3` decoupling capacitor (`DNP`) |
| `R37–R39` | 3 | `10 kΩ` (0603) | Yageo / Vishay | `Resistor_SMD:R_0603_1608Metric` | Pull-ups on `PSRAM_CS_N`, `SIO2`, `SIO3` (`DNP`) |
