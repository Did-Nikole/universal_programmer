# Universal Programmer — Project Specification

## Overview
A **dual-mode (PC-Tethered + Standalone Batch) Universal Programmer** supporting **STM32 SWD**, **JTAG**, and **AVR UPDI** targets:

1. **Standalone Batch Mode**: Powered via USB-C (5 V power bank or adapter), load custom `.upkg` bundles (uncompressed `ustar` TAR containing `manifest.json` + `firmware.bin`) from a **microSD card**, navigate & select source/mode via a **128×64 OLED display + EC11 rotary push-encoder**, press-and-hold a **dedicated `PROG` (EN-PROGRAMMING) tactile push button for 2 seconds** to program, monitor status via a **WS2812B RGB LED** & buzzer, and automatically **write a PASS/FAIL CSV report** back to the microSD card.
2. **PC-Tethered Mode**: Composite USB device (**CMSIS-DAP v2** for OpenOCD/pyOCD + **USB-CDC** for SerialUPDI + **USB Mass Storage** to mount the microSD card for drag-and-drop `.upkg` uploads & reading reports).
3. **Electrical Stage**: **1.1 V – 5.5 V** VREF-sensed direction-controlled level shifting (`SN74LXC1T45DBVR`, supports 1.2 V targets) + **12 V high-voltage UPDI boost & isolation circuit**.

---

## 1. System Block Diagram

```mermaid
flowchart LR
    PC["Host PC / 5V Power<br/>(USB-C: CMSIS-DAP + CDC + MSC)"]
    PWR["USB-C + 3.3V LDO<br/>(ESD, 500mA PTC)"]
    MCU["STM32F405RGT6 (LQFP64)<br/>168 MHz, 1 MB Flash, 192 KB RAM"]
    SD["microSD Card Slot<br/>(4-bit SDIO + FatFs)"]
    UI["128x64 I2C OLED<br/>+ EC11 Select Encoder<br/>+ Dedicated PROG Button<br/>+ WS2812B & Piezo Buzzer"]
    SHIFT["1.1V–5.5V Level Shifters<br/>(SN74LXC1T45DBVR, VREF-powered)"]
    HV["12V Boost + Isolation Switch<br/>(TPS61040 + High-Side FET)"]
    SWD["10-Pin 1.27mm<br/>SWD / JTAG Header"]
    UPDI["6-Pin 2.54mm<br/>UPDI Header (12V HV)"]

    PC <-->|USB-FS| PWR
    PWR -->|3.3V & D+/D-| MCU
    PWR -->|5V Input| HV
    MCU <-->|SDIO 4-bit| SD
    MCU <-->|I2C + Quad Enc + GPIO| UI
    MCU <-->|SWD/JTAG + DIR| SHIFT
    MCU <-->|Single-Wire USART| SHIFT
    MCU -->|HV_EN, PULSE_EN, ADC Sense| HV
    SHIFT <-->|1.8V–5.5V| SWD
    SHIFT <-->|1.8V–5.5V via HV Iso| UPDI
    HV -->|12V Current-Limited Pulse| UPDI
```

---

## 2. Hardware Architecture (KiCad 9)

### 2.1 Probe MCU: `STM32F405RGT6` (LQFP64)
- **Specs**: 168 MHz Cortex-M4F, **1 MB Flash**, **192 KB SRAM**, native **4-bit SDIO** peripheral for fast microSD reads/writes, USB-FS OTG (with 16 MHz HSE `3225` crystal), hardware **RTC with `VBAT` backup domain** (32.768 kHz LSE crystal on `PC14`/`PC15` + **CR2032** coin-cell battery holder for accurate offline timestamps), hardware quadrature encoder timer (`TIMx` for EC11), I²C for OLED, USART for UPDI, 12-bit ADC for VREF & 12 V rail sensing, and 64 pins with zero pin-mux conflicts.
- **Why STM32F405**: Ample Flash and SRAM headroom to run TinyUSB (`CMSIS-DAP v2` + `CDC` + `MSC`), FatFs, the 128×64 OLED UI, and standalone on-chip flashing engines for STM32, AVR UPDI, and JTAG simultaneously.

### 2.2 Standalone UI & Storage Peripherals
- **microSD Card Slot**: Push-push microSD socket connected via **4-bit SDIO** through ST's **`EMIF06-MSD02N16`** (6-line EMI filter, IEC 61000-4-2 ESD protection, and integrated pull-up resistors) + card-detect switch (`SD_CD`).
- **OLED Display**: **0.96" or 1.3" 128×64 I²C OLED** (`SSD1306` / `SH1106`) via 4-pin header (`3V3`, `GND`, `SCL`, `SDA`) mounted cleanly on the top face of the PCB.
- **User Controls (Separated for Safety)**:
  - **EC11 Rotary Push-Encoder** *(Menu Navigation & Select Only)*:
    - Hardware RC debouncing (10 kΩ + 10 nF) on `ENC_A`, `ENC_B`, and `ENC_SW`.
    - `ENC_A` / `ENC_B` wired to an STM32 hardware quadrature encoder timer.
    - `ENC_SW` used exclusively for **Select / Enter / Back** in the OLED menu.
  - **Dedicated `PROG` (`EN-PROGRAMMING`) Tactile Push Button**:
    - Separate tactile switch with hardware RC debouncing (10 kΩ + 10 nF) wired to an STM32 EXTI/GPIO (`PROG_BTN_N`, active-low).
    - **Push-and-hold (2.0 s)** arms and starts programming — completely decoupled from menu selection so navigating can never accidentally trigger a flash.
- **Status LED (`WS2812B`) & Buzzer**:
  - Single **`WS2812B`** addressable RGB LED powered directly from **3.3 V** (with 100 nF decoupling capacitor and 330 Ω series resistor — no level shifter needed), driven by a standard STM32 GPIO (`PB12`) using **cycle-accurate inline assembly bit-banging** (with `PRIMASK` interrupts saved/disabled for the ~30 µs 24-bit frame and restored immediately after).
  - Compact 3.3 V piezo buzzer (PWM-driven) for distinct PASS/FAIL audio feedback during rapid batch flashing.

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
| ↳ 5 blinks | 12 V HV UPDI boost fault (rail failed to reach 11.5 V – 12.5 V) | `5` |
| ↳ 6 blinks | Target not detected / SWD, JTAG, or UPDI connect timeout | `6` |
| ↳ 7 blinks | Target `IDCODE` / chip signature mismatch | `7` |
| ↳ 8 blinks | Target flash erase or write failure | `8` |
| ↳ 9 blinks | Post-flash verification (CRC32) failed | `9` |

### 2.3 Target Level Shifting (1.1 V – 5.5 V) & 12 V HV UPDI
- **Level Shifters**: Explicit direction-controlled dual-supply **`SN74LXC1T45DBVR`** transceivers (**1.1 V – 5.5 V**, `Ioff` partial-power-down when `VREF = 0 V`) instead of auto-direction translators, supporting 1.2 V through 5.0 V targets with clean edges on programming cables.
- **SWD / JTAG / SPI / I²C Header**: Standard **10-pin 1.27 mm ARM Cortex Debug** (2×5) carrying `SWDIO/TMS` (`CS_N`/`SDA`), `SWCLK/TCK` (`SCK`/`SCL`), `TDI` (`MOSI`), `TDO/SWO` (`MISO`), open-drain `nSRST` (`ISP RESET`), `VREF`, and `GND`, with 33 Ω series damping resistors and switchable 4.7 kΩ I²C pull-ups (`U14`/`U15` `SN74LXC1T45DBVR` controlled by `PB9`, Hi-Z when disabled for zero SWD/JTAG cross-talk).
- **UPDI + 12 V HV Header**: Physically separate **6-pin 2.54 mm UPDI** header (`UPDI`, `GND`, `VREF`) to prevent accidentally applying 12 V to ARM SWD pins:
  - `TPS61040` 5 V → 12.0 V boost converter (`HV_BOOST_EN` with hardware pull-down).
  - High-side P-MOSFET (`AO3401A`) + N-MOSFET (`2N7002`) driver + 150 Ω current-limiting resistor.
  - 15 V-rated analog/FET isolation switch disconnects the 5.5 V-max `SN74LVC1T45` from `UPDI` with firmware-enforced dead-time before pulsing 12 V.
  - STM32 ADC monitors both `VREF` (1.65 V – 5.5 V interlock) and `12V_HV` (11.5 V – 12.5 V interlock) before any programming or HV pulse begins.

### 2.4 Physical Form Factor
- **Benchtop / Handheld Pod**: ~85 × 50 mm, **4-layer PCB** (`Signal / GND / 3V3+Power / Signal`) for clean USB impedance, quiet analog ADC sensing, and ergonomic layout of the OLED, EC11 encoder, dedicated `PROG` button, WS2812B LED, microSD slot, USB-C port, and target headers.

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
