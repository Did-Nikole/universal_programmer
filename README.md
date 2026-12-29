# Universal Programmer

A tri-mode (**Standalone Batch + Self-Hosted LAN Web UI + PC-Tethered USB**) universal microcontroller programmer built on **`STM32F429ZIT6`** (2 MB Flash + 512 KB external FMC SRAM + native **10/100 RMII Ethernet**), supporting **STM32 SWD**, **JTAG**, **AVR UPDI (including 12 V high-voltage unlock)**, **SPI NOR Flash**, **AVR ISP**, and **I²C EEPROM** across **1.1 V – 5.5 V** targets.

## Key Features
- **Protocols**: STM32 SWD, JTAG, AVR UPDI (single-wire `USART3` 8E2 + direct 12 V HV pulse via `AO3401A` + `DG419DY`), **SPI NOR Flash** (`25Qxx`), **AVR ISP**, and **I²C EEPROM** (`24Cxx`, open-drain emulated with MOSFET-switched 1.1 V–5.5 V 4.7 kΩ pull-ups on `PB9`).
- **Wide Target Voltage (`1.1 V – 5.5 V`)**: Direction-controlled `SN74LXC1T45DBVR` dual-supply level shifters with live `VREF` ADC safety interlock (supports 1.2 V through 5.0 V DUTs) plus optional DNP programmable `1.26 V – 5.05 V` DUT power supply (`TPS63000` + `MCP4018` + `AP2171W` + `LM66100`).
- **3-Board Split KiCad 9 Architecture (`kicad/stm32f429zi/`)**:
  - **Main Board (`main_board/`, 6-Layer JLCPCB `JLC06161H-3313`, `100 × 100 mm`)**: `STM32F429ZIT6` (LQFP144), `IS61WV5128FBLL-10BLI` 512 KB parallel FMC SRAM (free POFV via-in-pad on 6L), `LAN8742A` + `HR911105A` 10/100 Ethernet, 4-bit SDIO microSD (`EMIF06-MSD02N16`), 90° shrouded target IDC headers (`J11`/`J12`) with `EXT_TRIG_N` & `TGT_DETECT_N`, `12 VDC` barrel jack (`J7`), plus standalone USB-C + local `AP2112K-3.3` LDO.
  - **Bottom PSU Board (`psu_board/`, 4-Layer JLCPCB `JLC04161H-7628`, `100 × 100 mm`)**: Receives `12V_IN_RAW` from Main Board via `J2.12 ↔ J8.12` → `F2` 3 A fuse → `TPS54302` `5.08 V / 3 A` synchronous buck + `SS34` OR-ing, direct `12 V` HV UPDI gate/sense/`DG419DY` pulse switch, optional DNP programmable DUT supply, and separated `2×6` (`J8`) + `2×5` (`J9`) stacking headers.
  - **Front Panel (`front_panel/`, 2-Layer JLCPCB Standard, `100 × 45 mm`)**: Bare 2.42" `SSD1309` 128×64 I²C OLED (with rear `MT3608` 12.6 V panel boost), EC11 rotary encoder (`SW3`), Omron `B3FS-4055P` + `B32-1360` cap **`PROG`** button (`SW4`), `PB2` `WS2812B` RGB status LED (`D4`), and 10-pin 1.0 mm FFC interconnect (`J6` ↔ `J13`).
- **Native 10/100 RMII Ethernet (`LAN8742A` + `HR911105A` RJ45 MagJack)**: Self-hosted embedded Web UI (`html/`) served directly from the `STM32F429ZIT6` over LAN (HTTP + DHCP/mDNS) for plug-and-play browser control and fast 100 Mbps `.upkg` uploads staged through the 512 KB FMC SRAM to microSD.
- **Standalone Batch Programming**:
  - **microSD Storage** (4-bit SDIO protected by ST `EMIF06-MSD02N16`) using a flat root filesystem (`*.upkg`, `*.batch.json`, `devices.json`, `programming.log`).
  - **`.upkg` Package Format**: Standard uncompressed POSIX `ustar` `.tar` archive containing `manifest.json` and `firmware.bin` (plus optional `flash_algo.bin`).
  - **Production Menu & Audio/Visual Feedback**: `Source`, `Mode`, `Action` (`Program` / `Erase Chip` / `Verify Only` / `Target Info`), auto-incrementing `Serial #` (with optional batch end/stop limit), `Batch / Auto-Show Last Report`, `Enter MSC Mode`, `Self-Test`, `WS2812B` Green / Blue / Amber / Red `1–9` error blink codes, and piezo buzzer.
  - **Timestamped Audit Logs**: Battery-backed RTC (32.768 kHz LSE + rechargeable Seiko `MS621FE` backup cell) logs every job to the microSD root.
- **SD-Card Auto-Updater Bootloader (`firmware.upd`)**: Self-contained 64 KB bootloader (`stm32f405/bootloader/`, Flash Sectors 0–3 @ `0x08000000`) checks the microSD root for `firmware.upd`, verifies `chip_id`, version, and STM32 hardware CRC32, tracks state/version in the onboard `U4` `24LC16BT-I/OT` (SOT-23-5) I²C EEPROM (`0x50`–`0x57`), flashes the 1,984 KB main application (`0x08010000`), renames `FIRMWARE.UPD` → `FIRMWARE.BAK`, and jumps cleanly to the app.
- **PC-Tethered Mode & Future Expansion**: Composite USB (`CMSIS-DAP v2` + `USB-CDC` SerialUPDI + `USB-MSC`), plus `PB14`/`PB15` (`USB_OTG_HS` Host) reserved N/C for future USB expansion.

## Repository Layout

```text
universal_programmer/
├── Makefile                    # Builds & tests both pc/ and stm32f405/
├── project.md                  # Full system architecture & specification
├── docs/
│   ├── DS_*.pdf                    # Archived manufacturer IC datasheets
│   ├── programmable_dut_supply.md  # Optional DNP 1.26V–5.05V buck-boost DUT supply design note
│   └── wifi_webui.md               # Legacy Web UI protocol spec (now self-hosted over LAN Ethernet)
├── html/                       # Zero-dependency embedded Web UI prototype + Bench Simulator
├── pc/                         # C++20 host CLI (.upkg packer/inspector & CSV report analyzer)
├── kicad/                      # KiCad 9 projects (0 ERC errors, unrouted 4-layer PCBs)
│   ├── BOM.md                  # Verified manufacturer BOM & footprints
│   ├── PINOUT.md               # STM32 pin assignments
│   ├── libs/                   # Project-local KiCad libraries (st_emif, issi_sram)
│   ├── stm32f429zi/            # Active Unified Split-PCB Project: Main (STM32F429ZIT6 + 512 KB FMC SRAM + LAN8742A Ethernet + USB-C standalone + stm32projectviewer config) + Break-Away Front Panel + Stacked 12V Bottom PSU (9-sheet, 1 PCB)
│   ├── parallel_zif_adapter/   # Plug-in SPI-to-Parallel 40-pin ZIF sub-PCB (3x MCP23S17)
│   └── archive/                # Archived STM32F405RG, STM32F407VG & STM32F429VG KiCad projects (*.tar.gz)
├── stm32f405/                  # Bare-metal STM32 firmware, SD bootflasher & host unit tests
│   └── bootloader/             # Git submodule: Did-Nikole/stm32_sdcard_bootloader (0x08000000)
```

## Build & Test

Requires `g++` (C++20), `make`, `python3`, and `arm-none-eabi-gcc`:

```bash
# Clone with the stm32_sdcard_bootloader submodule (or run `git submodule update --init --recursive`)
git clone --recursive <repo-url>

# Build PC CLI, 64 KB SD bootloader, main app, and firmware.upd (default MCU=f429zi)
make build -j $(nproc)

# Build STM32 firmware + firmware.upd for STM32F429ZI (default), or legacy f429vg / f407vg / f405rg
make -C stm32f405 MCU=f429zi VERSION=1.0.0 build

# Run both PC and STM32 host-side unit test suites
make test
```

### PC CLI Examples

```bash
# Pack an ELF or BIN file into a standalone .upkg (ustar TAR + manifest.json)
./pc/build/universal_programmer pack \
  --in firmware.elf --out motor_ctrl_v2.upkg \
  --protocol swd --target stm32g431 --idcode 0x2BA01477 \
  --vref-min 3000 --vref-max 3600 \
  --serial-addr 0x0801F800 --serial-prefix MC2-

# Verify a .upkg archive's manifest and payload CRC32
./pc/build/universal_programmer inspect motor_ctrl_v2.upkg

# Summarize a batch CSV report (or show only the latest entry)
./pc/build/universal_programmer report motor_ctrl_v2_report.csv
./pc/build/universal_programmer report motor_ctrl_v2_report.csv --last
```

## Documentation
- [project.md](project.md) — Full hardware, firmware, UX, `.upkg`, and CSV report specification.
- [kicad/BOM.md](kicad/BOM.md) — Manufacturer Bill of Materials and KiCad 9 footprint audit.
- [kicad/PINOUT.md](kicad/PINOUT.md) — Conflict-free STM32 pinout table.
- [docs/programmable_dut_supply.md](docs/programmable_dut_supply.md) — Rev 2 design note for a 1.1 V–5.0 V programmable DUT supply.

## Credits & License
- **Company**: [OpenApptNZ.com](https://OpenApptNZ.com)
- **Author**: Nikole
- **Co-Author**: Gemini
- **License**: [MIT No Attribution (MIT-0)](LICENSE)
