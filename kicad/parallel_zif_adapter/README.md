# SPI-to-Parallel 40-Pin ZIF Adapter Sub-PCB

A modular, plug-in **40-pin ZIF parallel EEPROM / Flash programmer daughterboard** that connects directly to the Universal Programmer's 10-pin target header (`J5`) over SPI — keeping the main programmer PCB uncluttered while enabling software-configurable **DIP-24 / DIP-28 / DIP-32 / DIP-40** parallel programming.

## Hardware Highlights
- **Direct 1:1 Plug-In (`J1`)**: 10-pin 1.27 mm header matching `J5` on `universal_programmer_stm32f429vg`:
  - Pin 1 (`VTref`) → `VDD` (`3.3 V` or `5.0 V`, supplied via `J2` or optional base-board DUT supply)
  - Pin 2 (`SWDIO/TMS`) → `SPI_CS_N` (`R1` 10 kΩ pull-up)
  - Pin 4 (`SWCLK/TCK`) → `SPI_SCK`
  - Pin 6 (`SWO/TDO`) → `SPI_MISO` (via `33 Ω` series damping resistors `R10`–`R12`)
  - Pin 8 (`NC/TDI`) → `SPI_MOSI`
  - Pin 10 (`~RESET`) → `SPI_RST_N` (`R2` 10 kΩ pull-up; resetting immediately tri-states all 40 ZIF pins)
  - Pins 3, 5, 9 → `GND`
- **40 True Bidirectional ZIF Pins (`3× MCP23S17-E/SO`, SOIC-28)**:
  - All 3 expanders share the 4-wire 10 MHz SPI bus with hardware addresses `000` (`U1`), `001` (`U2`), `010` (`U3`) (`IOCON.HAEN = 1`).
  - `U1` (`0x40`): `GPA0..7` = `ZIF_1..8`, `GPB0..7` = `ZIF_9..16`
  - `U2` (`0x42`): `GPA0..7` = `ZIF_17..24`, `GPB0..7` = `ZIF_25..32`
  - `U3` (`0x44`): `GPA0..7` = `ZIF_33..40`, `GPB0..7` = Power-rail & status control
- **Software-Switched High-Current `VCC` / `GND` Rails (`U3 GPB0..7`)**:
  - `GPB0` (`VCC40_EN_N`) → `Q1` (`AO3401A`) high-side `VDD` to **ZIF Pin 40** (DIP-40 / top-aligned DIP-32 & DIP-28)
  - `GPB1` (`VCC32_EN_N`) → `Q2` (`AO3401A`) high-side `VDD` to **ZIF Pin 32** (bottom-aligned DIP-32, e.g. `29F040`/`39SF040`)
  - `GPB2` (`VCC28_EN_N`) → `Q3` (`AO3401A`) high-side `VDD` to **ZIF Pin 28** (bottom-aligned DIP-28, e.g. `28C64`/`28C256`)
  - `GPB3` (`GND20_EN`) → `Q4` (`2N7002`) low-side `GND` to **ZIF Pin 20** (DIP-40)
  - `GPB4` (`GND16_EN`) → `Q5` (`2N7002`) low-side `GND` to **ZIF Pin 16** (DIP-32)
  - `GPB5` (`GND14_EN`) → `Q6` (`2N7002`) low-side `GND` to **ZIF Pin 14** (DIP-28)
  - `GPB6` (`ZIF_LED_EN`) → `D1` (Green `0603` LED via `R9` 1 kΩ — "ZIF LIVE" warning)
  - `GPB7` (`VPP_EN`) → `J3` spare 2-pin header for optional external `VPP` rail

## Bill of Materials (All Official KiCad 9 Footprints, Passives ≥ `0603`)

| Ref | Qty | Value / MPN | KiCad 9 Footprint | Role |
| :--- | :---: | :--- | :--- | :--- |
| `U1`–`U3` | 3 | `MCP23S17-E/SO` | `Package_SO:SOIC-28W_7.5x17.9mm_P1.27mm` | 16-bit SPI I/O expanders (addr `000`, `001`, `010`) |
| `J4` | 1 | `3M 240-1288-00-0602J` | `Socket:3M_Textool_240-1288-00-0602J_2x20_P2.54mm` | Universal wide-body 40-pin ZIF socket (0.3" & 0.6" DIP) |
| `J1` | 1 | 2×5 1.27 mm Header | `Connector_PinHeader_1.27mm:PinHeader_2x05_P1.27mm_Vertical_SMD` | 1:1 SPI ribbon cable link to Universal Programmer `J5` |
| `J2`, `J3` | 2 | 1×2 2.54 mm Header | `Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical` | External `VDD` (`5V`/`3.3V`) input & spare `VPP_EN` |
| `Q1`–`Q3` | 3 | `AO3401A` | `Package_TO_SOT_SMD:SOT-23` | High-side P-MOSFET `VCC` switches (ZIF 40 / 32 / 28) |
| `Q4`–`Q6` | 3 | `2N7002` | `Package_TO_SOT_SMD:SOT-23` | Low-side N-MOSFET `GND` switches (ZIF 20 / 16 / 14) |
| `D1` | 1 | Green LED | `LED_SMD:LED_0603_1608Metric` | "ZIF LIVE" socket power indicator |
| `R1`–`R8` | 8 | `10 kΩ` (0603) | `Resistor_SMD:R_0603_1608Metric` | `CS`/`RST` pull-ups + MOSFET gate pull-up/pull-downs |
| `R9` | 1 | `1 kΩ` (0603) | `Resistor_SMD:R_0603_1608Metric` | `D1` LED current-limiting resistor |
| `R10`–`R12` | 3 | `33 Ω` (0603) | `Resistor_SMD:R_0603_1608Metric` | `U1`–`U3` `SO` SPI MISO series damping resistors |
| `C1`–`C3` | 3 | `100 nF` (0603) | `Capacitor_SMD:C_0603_1608Metric` | `U1`–`U3` `VDD` decoupling capacitors |
| `C4` | 1 | `10 µF` (0805) | `Capacitor_SMD:C_0805_2012Metric` | Board `VDD` bulk capacitor |

## Files
- [parallel_zif_adapter.kicad_pro](parallel_zif_adapter.kicad_pro)
- [parallel_zif_adapter.kicad_sch](parallel_zif_adapter.kicad_sch) — Verified **0 ERC errors**
- [parallel_zif_adapter.kicad_pcb](parallel_zif_adapter.kicad_pcb) — Unrouted 85×65 mm 2-layer PCB (30 footprints, 59 nets) ready for manual placement & routing
