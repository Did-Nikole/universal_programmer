# Universal Programmer

A dual-mode (**PC-Tethered + Standalone Batch**) universal microcontroller programmer supporting **STM32 SWD**, **JTAG**, and **AVR UPDI (including 12 V high-voltage unlock)** across **1.1 V – 5.5 V** targets.

## Key Features
- **Protocols**: STM32 SWD, JTAG, AVR UPDI (single-wire 8E2 + isolated 12 V HV pulse via `MT3608` + `DG419DY`), **SPI NOR Flash** (`25Qxx`), **AVR ISP**, and **I²C EEPROM** (`24Cxx`, open-drain emulated with switchable 1.1 V–5.5 V 4.7 kΩ pull-ups on `PB9`).
- **Wide Target Voltage (`1.1 V – 5.5 V`)**: Direction-controlled `SN74LXC1T45DBVR` dual-supply level shifters with live `VREF` ADC safety interlock (supports 1.2 V through 5.0 V DUTs).
- **Standalone Batch Programming**:
  - **microSD Storage** (4-bit SDIO protected by ST `EMIF06-MSD02N16`) using a flat root filesystem (`*.upkg`, `*_report.csv`, `*_serial.txt`).
  - **`.upkg` Package Format**: Standard uncompressed POSIX `ustar` `.tar` archive containing `manifest.json` and `firmware.bin` (plus optional `flash_algo.bin`).
  - **Production UI**: 128×64 I²C OLED, EC11 rotary encoder (menu navigate & select only), dedicated **`PROG`** tactile button (**2.0 s push-and-hold** to arm & execute), 3.3 V inline-ASM `WS2812B` RGB status LED (Green / Blue / Amber / Red `1–9` error blink codes), and piezo buzzer.
  - **Production Menu**: `Source`, `Mode`, `Action` (`Program` / `Erase Chip` / `Verify Only` / `Target Info`), auto-incrementing `Serial #`, `Batch / Auto-Show Last Report`, `Enter MSC Mode`, and `Self-Test`.
  - **Timestamped CSV Reports**: Battery-backed RTC (32.768 kHz LSE + CR2032) logs `date,time,device_serial,status,...` to `<package>_report.csv` in the microSD root.
- **SD-Card Auto-Updater Bootloader (`firmware.upd`)**: Self-contained 64 KB bootloader (`stm32f405/bootloader/`, Flash Sectors 0–3 @ `0x08000000`) checks the microSD root for `firmware.upd`, verifies `chip_id`, version, and STM32 hardware CRC32, tracks state/version in the onboard `U16` `24LC16BT-I/OT` (SOT-23-5) I²C EEPROM (`0x50`–`0x57`), flashes the 960 KB main application (`0x08010000`), renames `FIRMWARE.UPD` → `FIRMWARE.BAK`, and jumps cleanly to the app.
- **Optional Wi-Fi Web UI Header (`J7`)**: 8-pin 2.54 mm expansion header (`+5V`, `+3V3`, `GND`, `USART1` `PA9`/`PA10`, `EN`/`IO0`/`RTS`) for a drop-in ESP32-C3/S3 or STM Wi-Fi module hosting a drag-and-drop browser UI (see [docs/wifi_webui.md](docs/wifi_webui.md)).
- **PC-Tethered Mode**: Composite USB (`CMSIS-DAP v2` + `USB-CDC` SerialUPDI + `USB-MSC`).

## Repository Layout

```text
universal_programmer/
├── Makefile                    # Builds & tests both pc/ and stm32f405/
├── project.md                  # Full system architecture & specification
├── docs/
│   ├── programmable_dut_supply.md  # Future Rev 2 note (1.1V–5.0V buck-boost DUT supply)
│   └── wifi_webui.md               # Optional J7 Wi-Fi companion header & browser Web UI spec
├── html/                       # Zero-dependency embedded Web UI prototype + Bench Simulator
├── pc/                         # C++20 host CLI (.upkg packer/inspector & CSV report analyzer)
├── kicad/                      # KiCad 9 projects (0 ERC errors, unrouted 4-layer PCBs)
│   ├── BOM.md                  # Verified manufacturer BOM & footprints
│   ├── PINOUT.md               # STM32 pin assignments
│   ├── libs/                   # Project-local KiCad libraries (st_emif, issi_sram)
│   ├── stm32f429vg/            # Active board: STM32F429VGT6 (LQFP100, 1 MB Flash, 256 KB RAM, 6-sheet)
│   ├── stm32f429zi/            # Active Top Main + Break-Away Front Panel: STM32F429ZIT6 + 512 KB FMC SRAM (4-layer, 6-sheet, USB-C standalone capable)
│   ├── stm32f429zi_psu/        # Active Bottom PSU Board: 12V -> 5V/3A TPS54302 buck, 12V HV UPDI switch, DNP DUT supply, 2x6/2x5 stacking headers (2-layer)
│   ├── parallel_zif_adapter/   # Plug-in SPI-to-Parallel 40-pin ZIF sub-PCB (3x MCP23S17)
│   └── archive/                # Archived STM32F405RG & STM32F407VG KiCad projects (*.tar.gz)
├── stm32f405/                  # Bare-metal STM32 firmware, SD bootflasher & host unit tests
│   └── bootloader/             # Git submodule: Did-Nikole/stm32_sdcard_bootloader (0x08000000)
```

## Build & Test

Requires `g++` (C++20), `make`, `python3`, and `arm-none-eabi-gcc`:

```bash
# Clone with the stm32_sdcard_bootloader submodule (or run `git submodule update --init --recursive`)
git clone --recursive <repo-url>

# Build PC CLI, 64 KB SD bootloader, 960 KB main app, and firmware.upd (default MCU=f405rg)
make build -j $(nproc)

# Build STM32 firmware + firmware.upd for STM32F407VG, STM32F429VG, or STM32F429ZI
make -C stm32f405 MCU=f407vg VERSION=1.0.0 build
make -C stm32f405 MCU=f429vg VERSION=1.0.0 build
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
