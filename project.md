# Universal Programmer — Project Specification

## Overview
A **tri-mode (Standalone Batch + Self-Hosted LAN Web UI + PC-Tethered USB) Universal Programmer** built around **`STM32F429ZIT6` (LQFP144)** + **512 KB external FMC SRAM** + **native 10/100 RMII Ethernet**, supporting **STM32 SWD**, **JTAG**, **AVR UPDI (12 V HV)**, **SPI NOR Flash**, **AVR ISP**, and **I²C EEPROM** targets:

1. **Standalone Batch Mode**: Powered from `12 VDC` (Bottom PSU Board) or standalone USB-C, load custom `.upkg` bundles (uncompressed `ustar` TAR containing `manifest.json` + `firmware.bin`) from a **microSD card**, navigate & select source/mode via a **2.42" 128×64 `SSD1309` OLED display + EC11 rotary push-encoder**, press-and-hold a **dedicated `PROG` (EN-PROGRAMMING) tactile push button for 2 seconds** to program, monitor status via a **`PB2` `WS2812B` RGB LED** & buzzer, and automatically **write timestamped PASS/FAIL logs** back to the microSD card.
2. **Self-Hosted LAN Web UI Mode**: Native **10/100BASE-TX RMII Ethernet (`LAN8742A` + `HR911105A` RJ45 MagJack)** allows the `STM32F429ZIT6` (2 MB Flash + 512 KB FMC SRAM) to self-host the zero-dependency embedded Web UI (`html/`) over LAN (HTTP + DHCP/mDNS) for drag-and-drop 100 Mbps `.upkg` uploads, batch management, live status, and log downloads — with zero Wi-Fi provisioning or external ESP32 companion required.
3. **PC-Tethered Mode**: Composite USB device (**CMSIS-DAP v2** for OpenOCD/pyOCD + **USB-CDC** for SerialUPDI + **USB Mass Storage** to mount the microSD card).
4. **Electrical Stage & Stacked Split-PCB Design**: **1.1 V – 5.5 V** VREF-sensed direction-controlled level shifting (`SN74LXC1T45DBVR`), MOSFET-switched 4.7 kΩ I²C pull-ups (`PB9`), direct **12 V high-voltage UPDI pulse & isolation switch (`AO3401A` + `DG419DY`)**, and optional DNP programmable `1.26 V – 5.05 V` DUT power supply on the stacked Bottom PSU PCB.

---

## 1. System Block Diagram

```mermaid
flowchart LR
    PSU["Bottom PSU PCB (100x100mm, 2L)<br/>12VDC -> TPS54302 5.08V/3A Buck<br/>+ Direct 12V HV UPDI (DG419DY)<br/>+ Optional DNP Prog. DUT Supply"]
    PC["Host PC / Standalone USB-C<br/>(USB-FS: CMSIS-DAP + CDC + MSC)<br/>+ Local AP2112K-3.3 LDO"]
    LAN["10/100 LAN Ethernet<br/>(LAN8742A RMII PHY + HR911105A<br/>1500Vrms MagJack -> Self-Hosted Web UI)"]
    MCU["STM32F429ZIT6 (LQFP144)<br/>168 MHz, 2 MB Flash, 256 KB SRAM"]
    SRAM["512 KB Parallel FMC SRAM<br/>(IS61WV5128FBLL-10BLI, Bank 1)"]
    SD["microSD Card Slot<br/>(4-bit SDIO + EMIF06 + 24LC16B)"]
    UI["Break-Away Front Panel (100x45mm)<br/>2.42in SSD1309 OLED + EC11 Encoder<br/>+ Dedicated PROG Button + PB2 WS2812B"]
    SHIFT["1.1V–5.5V Level Shifters<br/>(SN74LXC1T45DBVR + FET I2C PU)"]
    SWD["10-Pin 1.27mm<br/>SWD / JTAG / SPI / I2C"]
    UPDI["6-Pin 2.54mm<br/>UPDI Header (12V HV)"]

    PSU <-->|J_PWR 2x6 + J_CTRL 2x5| MCU
    PC <-->|USB-FS + 5V OR-ing| MCU
    LAN <-->|RMII AF11 + PA8 NRST| MCU
    MCU <-->|30-Pin FMC Bus| SRAM
    MCU <-->|SDIO 4-bit + I2C1| SD
    MCU <-->|10-Pin FFC J6/J13| UI
    MCU <-->|SWD/JTAG/SPI/I2C| SHIFT
    MCU <-->|USART3 8E2 + DIR| SHIFT
    SHIFT <-->|1.1V–5.5V| SWD
    PSU -->|12V Current-Limited Pulse| UPDI
    SHIFT <-->|1.1V–5.5V via DG419DY| UPDI
```

---

## 2. Hardware Architecture (KiCad 9 — Unified Split-PCB Project)

### 2.1 Probe MCU & Memory: `STM32F429ZIT6` (LQFP144) + `512 KB` FMC SRAM
- **MCU Specs**: 168 MHz Cortex-M4F, **2 MB Flash** (64 KB SD-card auto-updater bootloader + **1,984 KB** application space), **256 KB internal SRAM** (192 KB main + 64 KB CCM), native **10/100 Ethernet MAC (RMII)**, native **4-bit SDIO**, **USB-FS OTG** (`PA11`/`PA12` with 16 MHz HSE `3225` crystal) plus reserved **`USB_OTG_HS`** (`PB14`/`PB15` marked N/C for future expansion), hardware **RTC with `VBAT` backup domain** (32.768 kHz LSE crystal on `PC14`/`PC15` + rechargeable **Seiko `MS621FE`** 5.5 mAh cell trickle-charged from `+3V3` via `BAT54WS` Schottky + `1 kΩ`), hardware quadrature encoder (`TIM3` on `PA6`/`PB5`), `I2C1` (`PB6`/`PB7`), `USART3` UPDI (`PD8`/`PD9`), and 12-bit `ADC1` (`PA0` `VREF_SENSE`, `PA3` `HV_12V_SENSE`).
- **External 512 KB Parallel SRAM (`U8`, `IS61WV5128FBLL-10BLI`)**: 36-ball mini-BGA (`0x60000000`, FMC Bank 1 `NE1`) provides fast zero-wear staging for 100 Mbps Ethernet `.upkg` uploads, firmware unpacking/verification, and batch buffering without slamming the microSD card.
- **Bootloader EEPROM (`U4`, `24LC16BT-I/OT`, SOT-23-5)**: Shares `I2C1` (`0x50`–`0x57`) for `firmware.upd` version and flashing-state tracking.

### 2.2 Native 10/100 RMII Ethernet (`sheet_ethernet.kicad_sch`)
- **PHY (`U7`, `LAN8742A-CZ-TR`, QFN-24)**: Strapped for `PHYAD=0`, internal `1.2 V` `VDDCR` LDO enabled (`1 µF` + `470 pF`), `12.1 kΩ 1%` `RBIAS`, `1.5 kΩ` `MDIO` pull-up, `PA8` hardware reset (`ETH_NRST`), and `25 MHz` `3225` crystal (`Y3`) generating the `50 MHz` `REF_CLK` output to `PA1` via `33 Ω` damping.
- **RJ45 MagJack (`J10`, `HR911105A`)**: Integrated 10/100 magnetics (1500 Vrms galvanic isolation) + Green Link / Yellow Activity LEDs (active-high to preserve `REGOFF=0` & `nINTSEL=0` straps), 4× `49.9 Ω 1%` terminations to ferrite-filtered `+3V3_ETH`, and `1 nF 2 kV` || `1 MΩ` shield RC.

### 2.3 Standalone UI & Storage Peripherals
- **microSD Card Slot (`J5`, Molex `104031-0811`)**: Connected via **4-bit SDIO** through ST's **`EMIF06-MSD02N16`** (`U3`, 6-line EMI filter, IEC 61000-4-2 ESD protection, and integrated pull-up resistors) + mechanical card-detect (`PD3`).
- **Break-Away Front Panel (`sheet_front_panel.kicad_sch`)**:
  - Bare **2.42" 128×64 I²C OLED (`GME12864-103` / `SSD1309`)** mounted directly into twist-lock bezel slots (`H15`) with a `20.0 × 2.5 mm` wrap-around ribbon slot to a rear `B.Cu` 24-pin 0.5 mm FPC connector (`J14`) and dedicated `MT3608` (`U20`) 12.6 V panel boost circuit.
  - **EC11 Rotary Push-Encoder** (`SW1`, hardware RC debounced on `PA6`/`PB5` `TIM3` + `PB0` select click — menu navigation & select only).
  - **Dedicated `PROG` Tactile Push Button** (`SW2`, `PB1`, active-low, **2.0 s push-and-hold** to arm and execute).
  - **`WS2812B` RGB Status LED (`D4`)** on **`PB2` (`BOOT1`)** powered directly from 3.3 V via `330 Ω` using cycle-accurate inline-ASM bit-banging, plus `PB8` (`TIM4_CH3`) piezo buzzer (`BZ1`) for PASS/FAIL feedback.

#### WS2812B Status & Error Blink Codes (`0–9`)
| Color / Pattern | Meaning | Error Code |
| :--- | :--- | :---: |
| **Solid Green** | Self-test OK / Ready / Last program PASS | `0` |
| **Pulsing / Solid Blue** | Programming in progress (hold-to-arm / erasing / flashing / verifying) | `0` |
| **Solid Amber** | Waiting for target / USB-MSC active / VREF not detected yet | `0` |
| **Flashing Red (`N` blinks + 1.5 s pause)** | **Error State** (logged as `error_code` in SD CSV report & OLED): | `1–9` |
| ↳ 1 blink | Self-test failure (internal rail / peripheral fault) | `1` |
| ↳ 2 blinks | microSD card missing, mount error, or report write failure | `2` |
| ↳ 3 blinks | Invalid `.upkg` (corrupt TAR, bad `manifest.json`, or CRC error) | `3` |
| ↳ 4 blinks | Target `VREF` out of allowed bounds (`vref_min_mv` – `vref_max_mv`) | `4` |
| ↳ 5 blinks | 12 V HV UPDI rail fault (rail failed to reach 11.5 V – 12.5 V) | `5` |
| ↳ 6 blinks | Target not detected / SWD, JTAG, or UPDI connect timeout | `6` |
| ↳ 7 blinks | Target `IDCODE` / chip signature mismatch | `7` |
| ↳ 8 blinks | Target flash erase or write failure | `8` |
| ↳ 9 blinks | Post-flash verification (CRC32) failed | `9` |

### 2.4 Target Level Shifting (1.1 V – 5.5 V) & Direct 12 V HV UPDI
- **Level Shifters**: Explicit direction-controlled dual-supply **`SN74LXC1T45DBVR`** transceivers (`U14`–`U19`, **1.1 V – 5.5 V**, `Ioff` partial-power-down when `VREF = 0 V`).
- **SWD / JTAG / SPI / I²C Header (`J11`, 90° Shrouded `2×5` `2.54 mm` IDC)**: Carries `SWDIO/TMS` (`CS_N`/`SDA`), `SWCLK/TCK` (`SCK`/`SCL`), `TDI` (`MOSI`), `TDO/SWO` (`MISO`), open-drain `nSRST` (`ISP RESET`), `VREF`, `GND`, **`EXT_TRIG_N`** (Pin 7, jig micro-switch trigger), and **`TGT_DETECT_N`** (Pin 9, `GNDDetect` cable/jig presence sense), with 33 Ω series damping resistors and **MOSFET-switched 4.7 kΩ I²C pull-ups** (`Q4` `2N7002` + `Q5`/`Q6` `AO3401A` controlled by `PB9`).
- **UPDI + 12 V HV Header (`J12`, 90° Shrouded `2×3` `2.54 mm` IDC)**: Physically separate 6-pin UPDI header (`TGT_UPDI`, `TGT_VREF`, `GND`, `TGT_DETECT_N` on Pin 4, `TGT_NRST` on Pin 5, `EXT_TRIG_N` on Pin 6):
  - Driven directly from the Bottom PSU Board's `12 VDC` input (no boost converter needed on the HV rail!) via high-side `AO3401A` (`Q1`) + `2N7002` (`Q2`) gate switch (`PB12` `HV_BOOST_EN`) and `150 Ω` current-limiting resistor.
  - 44 V-rated break-before-make SPDT switch **`DG419DY-T1-E3`** (`U9`, `PB10` `HV_PULSE_EN`, default NC = `UPDI_DATA_LV`, NO = `HV_PULSE_LIM`) isolates the 5.5 V-max `SN74LXC1T45` during 12 V pulses.
  - STM32 `ADC1` monitors both `VREF` (`PA0`) and `12V_HV` (`PA3`) before any programming or HV pulse begins.
- **Production Jig Auto-Trigger & Cable Presence Interlock (`PF9` / `PF10`)**:
  - `EXT_TRIG_N` (`PF9`, active-low, `10 kΩ` pull-up + `1 kΩ`/`100 nF` RC debounce) and `TGT_DETECT_N` (`PF10`, active-low GND-sense, matching RC debounce) are shared across both `J11` and `J12`.
  - Firmware enforces a **4-way safety interlock** before auto-triggering a jig run: (1) `Jig Auto-Trigger` explicitly enabled in software (`OFF` by default), (2) `TGT_DETECT_N == LOW` (cable/jig physically seated), (3) `VREF_SENSE` within target bounds, and (4) `EXT_TRIG_N` held `LOW` continuously for **500 ms** (rejects accidental bumps/knocks).

### 2.5 3-Board Stacked Mechanical Form Factor (`kicad/stm32f429zi/`)
Split into 3 standalone KiCad 9 projects tailored to each board's optimal JLCPCB layer count:
- **Main Board (`main_board/`, `100 × 100 mm`, 6-layer JLCPCB `JLC06161H-3313`)**: `F.Cu / In1.Cu (GND) / In2.Cu (Sig) / In3.Cu (Sig) / In4.Cu (+3V3) / B.Cu`, free via-in-pad (POFV) for the 36-ball BGA SRAM, 90 Ω USB & 100 Ω Ethernet diff pairs, `J7` 12 V barrel jack, standalone USB-C + local `AP2112K-3.3` LDO.
- **Bottom PSU Board (`psu_board/`, `100 × 100 mm`, 4-layer JLCPCB `JLC04161H-7628`)**: `In1.Cu = GND`, `In2.Cu = +5V`, exact `0.000 mm` shared origin `(20, 20) → (120, 120)` with `main_board` for M3 holes (`H5`–`H8`) and stacking headers (`J8`/`J9`).
- **Front Panel (`front_panel/`, `100 × 45 mm`, 2-layer JLCPCB Standard)**: 6× M2.5 mounting holes, bare 2.42" OLED bezel + rear boost, Omron `B3FS-4055P` + `B32-1360` `PROG` button, `EC11E-15SW` encoder, and reversible 10-pin 1.0 mm FFC interconnect (`J6` ↔ `J13`).
- **Bottom PSU PCB (`100 × 80 mm`, 2-layer)**: Stacks underneath the Main PCB on 4× shared M3 corner standoffs (`H8–H11 ↔ H12–H15`) via physically separated `2×6` Power/HV (`J10 ↔ J12`) and `2×5` 3.3 V Control (`J11 ↔ J13`) 2.54 mm headers. Hosts the `12 VDC` `5.5×2.1 mm` barrel jack (`J14`), `TPS54302` `5.08 V / 3 A` synchronous buck (`U20`), `SS34` OR-ing (`D6`), 12 V HV UPDI stage (`Q8`/`Q9`/`U21`), and optional DNP programmable `1.26–5.05 V` DUT supply (`U22`–`U25`).

---

## 3. Standalone UX & Production Menu

```mermaid
stateDiagram-v2
    [*] --> HomeScreen
    HomeScreen --> SelectSource : Click "Source"
    HomeScreen --> SelectMode : Click "Mode"
    HomeScreen --> SelectAction : Click "Action"
    HomeScreen --> SerialMenu : Click "Serial #"
    HomeScreen --> BatchMenu : Click "Batch / Prod"
    HomeScreen --> MscMode : Click "Enter MSC Mode"
    HomeScreen --> SelfTest : Click "Self-Test"

    SelectSource --> HomeScreen : Pick .upkg from SD root
    SelectMode --> HomeScreen : Auto / SWD / JTAG / UPDI / UPDI+12V
    SelectAction --> HomeScreen : Program / Verify Only / Erase / Target Info
    SerialMenu --> HomeScreen : Toggle / View Next Serial / Reset Counter
    BatchMenu --> HomeScreen : Yield Stats / RDP Lock / Auto-Next
    MscMode --> HomeScreen : Safely Eject & Click to Exit MSC
    SelfTest --> HomeScreen : Done (Green=OK / Red=Code 1)

    HomeScreen --> HoldToProgram : Push & Hold PROG Button
    HoldToProgram --> HomeScreen : Released < 2.0s (Cancel)
    HoldToProgram --> ExecuteAction : Held >= 2.0s (Armed!)
    ExecuteAction --> WriteReport : Program / Erase / Verify
    WriteReport --> ResultScreen : Append CSV report to SD root
    ResultScreen --> HomeScreen : Click Encoder or Hold PROG for Next Device
```

### 3.1 OLED Menu Structure (EC11 Rotate & Click)
- **Home Screen (128×64 OLED)**:
  - Top bar: Active mode (`SWD`/`UPDI`/`JTAG`), live `VREF` (e.g. `3.31V`), batch `P:12 F:0`, SD icon.
  - Scrollable menu items:
    1. **`Source`**: Browse & select `*.upkg` directly from the microSD root directory (shows filename, target family, CRC).
    2. **`Mode`**: `Auto (from .upkg)`, `SWD`, `JTAG`, `UPDI`, or `UPDI + 12V HV`.
    3. **`Action`** *(executed on 2 s `PROG` hold)*:
       - **`Program`** *(default)*: Erase → Flash (+ optional serial patch) → Verify CRC → Optional Lock.
       - **`Erase Chip`**: Mass-erase / chip-erase target (including 12 V HV unlock if UPDI+12V mode is selected) without flashing.
       - **`Verify Only`**: Read back target flash and verify CRC32 against the selected `.upkg` without modifying flash (ideal for QA spot checks).
       - **`Target Info`**: Connect and display `VREF`, `IDCODE`, MCU family, 96-bit `UID`, and readout-protection state without erasing.
    4. **`Serial #` (Serial Versioning)**:
       - Enable/disable auto-incrementing serial number injection (for targets/packages that define a `serial` region in `manifest.json`, e.g., STM32 flash info page or AVR USERROW/EEPROM).
       - Displays next serial (e.g. `MC2-000142`), persisted in `<package>_serial.txt` in the microSD root so power cycles never issue duplicate serials.
       - Increments **only on PASS** and records the assigned serial in the CSV report.
    5. **`Batch / Prod`**:
       - **Batch Yield**: Shows `PASS / FAIL` counts and last error code, with option to reset batch counter.
       - **Readout Lock (RDP / UPDI Lock)**: Shows/toggles post-verify protection lock (defaults to `manifest.json` setting; requires confirmation to enable).
       - **Continuous Auto-Next** *(optional)*: When enabled after arming, automatically detects a new target (new `UID` after `VREF` settles) and programs without needing to re-hold `PROG` for high-volume pogo-pin jigs (off by default — manual 2 s `PROG` hold is default).
       - **Last Report / Auto-Show**:
         - **`View Last Report`**: Reads and displays the last line of `<package>_report.csv` directly on the OLED (`date/time`, `device_serial`, `status`, `UID`, `VREF`, `error_code`, `duration_ms`), scrollable with the EC11 encoder.
         - **`Auto-Show Last Report`** *(toggle)*: When enabled, automatically displays the newly logged CSV line on the OLED after every programming/verify/erase run (and when selecting a package) to confirm SD write integrity on the spot.
       - **Set Clock**: View/adjust the battery-backed RTC date & time (also auto-synced via USB using `universal_programmer sync-time`).
    6. **`Enter MSC Mode`**: Safely flushes and unmounts local FatFs, mounts the microSD card over **USB Mass Storage** to the host PC for drag-and-drop `.upkg` uploads and report retrieval (WS2812B shows Solid Amber). Clicking the encoder safely disconnects USB-MSC and remounts FatFs.
    7. **`Self-Test`**: Runs on-demand hardware check (3.3 V / 5 V rails, ADC calibration, 12 V HV boost ramp & discharge check, RTC tick check, microSD R/W test, buzzer & WS2812B sweep).
  - Bottom prompt: `[Hold PROG 2s: Program]` (updates dynamically to match selected Action, e.g., `[Hold PROG 2s: Erase]`).

- **2-Second Push-Hold on `PROG` Button**: Holding the dedicated `PROG` button fills a smooth 2.0 s progress bar on the OLED (`HOLD PROG... 1.4s`) — releasing early cancels safely; reaching 2.0 s beeps and executes the selected Action.
- **Batch Speed**: After `PASS` (solid green + double high beep) or `FAIL` (flashing red error code + low buzz), the screen stays on the summary (showing UID, assigned serial, and batch tally) so the operator can move probes to the next board and hold `PROG` for 2 s again immediately.

---

## 4. Custom Package Format (`.upkg`) & SD Reports

### 4.1 Flat Root (`/`) microSD Layout & `.upkg` / `.batch.json` Files
All files live directly in the **root directory (`/`)** of the microSD card (no nested folders) so packages, batch configs, device definitions, and the unified audit log are immediately accessible via USB-MSC or the Web UI:
- `devices.json` — Data-driven IC profile table (`protocol`, `hv_capable`, `idcode`, `flash_size`, `page_size`, `vref_min_mv`/`vref_max_mv`, `driver`) so new ICs can be added without reflashing firmware.
- `<name>.upkg` — Firmware package archive (uncompressed POSIX `ustar` `.tar` containing `manifest.json` + `firmware.bin` + optional `flash_algo.bin`).
- `<name>.batch.json` — Optional batch run configuration matching the `.upkg` stem, defining the serial range (`start_id`, `end_id`, `next_id`, `prefix`, `width`, `serial_addr`) so standalone or Web UI batch runs automatically track progress and stop once `next_id > end_id`:
  ```json
  {
    "package": "motor_ctrl_v2.upkg",
    "batch_name": "PROD-2026-W51",
    "prefix": "MC2-",
    "start_id": 1,
    "end_id": 50,
    "next_id": 1,
    "width": 6,
    "serial_addr": "0x0801F800"
  }
  ```
- `programming.log` — Single unified Unix-timestamped audit log for **every** programming, verify, erase, identify, and HV unlock job (regardless of whether triggered via CLI, standalone OLED, or Web UI).

Internally, a `.upkg` is a standard **uncompressed POSIX `ustar` `.tar` archive**, making it inspectable with standard OS tools (`tar -tf app.upkg`) and trivial to stream on the STM32 with zero decompression RAM (fixed 512-byte headers → direct sector-aligned SD streaming):

- **Contents of `<name>.upkg` (`.tar`)**:
  1. `manifest.json` — Target & programming properties (parsed on STM32 with a lightweight zero-alloc JSON parser such as `jsmn`):
     ```json
     {
       "format_version": 1,
       "name": "motor_ctrl_v2",
       "protocol": "swd",
       "target_family": "stm32g431",
       "expected_idcode": "0x2BA01477",
       "clock_hz": 4000000,
       "vref_min_mv": 3000,
       "vref_max_mv": 3600,
       "hv_updi_unlock": false,
       "mass_erase": true,
       "verify": true,
       "readout_protect": false,
       "reset_after": true,
       "serial": {
         "enabled": true,
         "address": "0x0801F800",
         "format": "ascii",
         "prefix": "MC2-",
         "start": 1,
         "width": 6
       },
       "payload": {
         "file": "firmware.bin",
         "base_address": "0x08000000",
         "size": 48128,
         "crc32": "0x9F2A11C4"
       }
     }
     ```
  2. `firmware.bin` — Raw binary image extracted from `.elf` or copied from `.bin` by the host CLI.
  3. *(Optional)* `flash_algo.bin` — Position-independent CMSIS Flash Algorithm blob for arbitrary Cortex-M targets.

### 4.2 Unified Audit Log Written to microSD Root (`/programming.log`)
Every operation across all workflows (CLI one-off, standalone MSC batch, Web UI one-off, Web UI batch) appends a single Unix-timestamped line (`<unix_ts> [success|error|info] <message> <key=value details>`) to `/programming.log` (flushed & synced immediately using the CR2032 battery-backed RTC) for automated auditing:
```text
1766017395 [success] PROGRAM pkg=motor_ctrl_v2.upkg proto=SWD target=stm32g431 serial=MC2-000001 batch=1/50 id=0x2BA01477 uid=003A0021-3132510A-20363851 vref=3295mV hv=0 err=0 dur=1420ms crc=0x9F2A11C4
1766017403 [error] PROGRAM pkg=motor_ctrl_v2.upkg proto=SWD target=stm32g431 err=4 reason="VREF out of bounds" vref=1020mV dur=45ms
1766017412 [info] IDENTIFY proto=UPDI target=attiny1616 id=0x001E9421 vref=3310mV hv=1 dur=80ms
```

---

## 5. Software & Firmware Architecture

### 5.1 STM32 Firmware (`stm32f405/`)
- **USB Stack (TinyUSB Composite)**:
  - **CMSIS-DAP v2** (WinUSB Bulk) for PC-tethered SWD/JTAG (`OpenOCD` / `pyOCD`).
  - **USB-CDC** for PC-tethered SerialUPDI (`avrdude` / `pymcuprog`).
  - **USB Mass Storage (MSC)** exposing the microSD card as a removable drive when plugged into a PC (auto-unmounted while standalone flashing is active to prevent filesystem corruption).
- **Standalone Flash Engine**:
  - **SWD Flasher**: Connects via SW-DP, reads `IDCODE` & STM32 96-bit `UID`, loads/runs target flash routine (or built-in STM32 flash controllers for F1/F4/G0/G4/L4), streams `.upkg` from SD in 4 KB chunks, verifies CRC32.
  - **UPDI Flasher**: Optional 12 V HV pulse → UPDI SYNC/SIB/NVMCTRL erase, page write, and verify.
  - **JTAG Engine**: TAP state machine, IDCODE check, SVF/XSVF or boundary-scan/JTAG-DP streaming from `.upkg`.
- **UI, Status & Storage**: FatFs over 4-bit SDIO, `SSD1306` OLED driver, EC11 rotary encoder + `PROG` button state machine, inline-ASM `WS2812B` driver, and PWM buzzer.

### 5.2 C++20 Host CLI (`pc/`)
Built with `pc/Makefile` (or from repo root via `make build -j $(nproc)` / `make test`):
- `universal_programmer pack --in firmware.elf --out firmware.upkg --protocol swd --target stm32g431 [--hv-updi] [--vref 3.0-3.6]` — Extracts loadable binary payload from `.elf` (or reads `.bin`), computes CRC32, generates `manifest.json`, and packs an uncompressed `ustar` `.upkg` archive.
- `universal_programmer inspect firmware.upkg` — Reads `manifest.json` and verifies `firmware.bin` CRC32 inside the `.upkg` archive.
- `universal_programmer report /path/to/report.csv` — Summarizes batch yield (PASS/FAIL counts, error code breakdown, duplicate UIDs, timing stats).
- `universal_programmer status` / `updi-unlock` / `sync-time` — Live USB probe telemetry (VREF, 12 V rail), manual HV pulse control, and syncing the probe's battery-backed RTC to host time when tethered.

---

## 6. Repository Layout & Phased Roadmap

```text
universal_programmer/
├── project.md          # This system architecture & design specification
├── Makefile            # Top-level convenience Makefile (delegates to pc/)
├── pc/                 # Phase 1: Host CLI (.upkg packer/inspector, CSV report tool, USB control)
│   ├── Makefile
│   ├── src/
│   ├── tests/
│   └── build/
├── docs/               # Design notes (`programmable_dut_supply.md`, `wifi_webui.md`)
├── kicad/              # Phase 2: Processor-named KiCad 9 projects (0 ERC errors, unrouted 4-layer PCBs)
│   ├── libs/           # Project-local KiCad libraries (st_emif: EMIF06-MSD02N16)
│   ├── PINOUT.md
│   ├── BOM.md
│   ├── stm32f405rg/    # STM32F405RGT6 (LQFP64, 1 MB Flash, 192 KB RAM)
│   ├── stm32f407vg/    # STM32F407VGT6 (LQFP100, 1 MB Flash, 192 KB RAM)
│   └── stm32f429vg/    # STM32F429VGT6 (LQFP100, 1 MB Flash, 256 KB RAM)
└── stm32f405/          # Phase 3: STM32F405RGT6 firmware (TinyUSB, FatFs, OLED, SWD/UPDI/JTAG, WS2812B)
```

| Phase | Deliverable | Directory | Verification |
| :--- | :--- | :--- | :--- |
| **Phase 1** | **Package Format & C++20 Host Tool** (`.upkg` `ustar` TAR + `manifest.json` packer, inspector, report analyzer, unit tests) | `pc/` | `make build` + `make test` pass |
| **Phase 2** | **KiCad 9 Hardware Design** (`STM32F405RGT6`, 1.8V–5.5V level shifters, 12V HV boost/iso, microSD, OLED, EC11 encoder, `PROG` button, WS2812B, 4-layer PCB) | `kicad/` | KiCad ERC = 0, DRC = 0, 2D/3D renders |
| **Phase 3** | **STM32 Firmware** (TinyUSB CMSIS-DAP + CDC + MSC, FatFs, OLED + EC11 + `PROG` menu, ASM WS2812B, standalone SWD/UPDI/JTAG flashers, CSV report writer) | `stm32f405/` | Clean `arm-none-eabi-gcc` build + host-side protocol/state-machine tests |
| **Phase 4** *(Future)* | **MCP Server / Tool Integration** — Expose `.upkg` packing/inspection, live probe status (`VREF`/`12V`), flashing, HV-UPDI unlock, and CSV batch report queries as MCP tools once hardware & firmware are working | `pc/` | MCP tool schema & end-to-end tool call tests |
