# Optional Wi-Fi Companion Module & Web UI Specification

An optional **8-pin 2.54 mm expansion header (`J7`, `WIFI_EXP_8P`)** allows plugging in an off-the-shelf **ESP32-C3 / ESP32-S3** (or STM32WB/WL) Wi-Fi companion module to provide browser-based control with zero BOM cost when unpopulated.

---

## 1. Hardware Header Pinout (`J7` — `WIFI_EXP_8P`, 2.54 mm 1×8)

| Pin | Net | STM32 Pin | Function |
| :-: | :--- | :---: | :--- |
| 1 | `+5V` | — | 5 V power for ESP32 module's own onboard 3.3 V LDO (avoids loading `U3` during 400 mA Wi-Fi TX peaks) |
| 2 | `+3V3` | — | 3.3 V power for low-power 3.3 V-only Wi-Fi modules |
| 3 | `GND` | — | Ground |
| 4 | `WIFI_TX` | `PA9` (`USART1_TX`) | STM32 → Wi-Fi RX (921,600 bps default, up to 2 Mbps) |
| 5 | `WIFI_RX` | `PA10` (`USART1_RX`) | Wi-Fi TX → STM32 |
| 6 | `WIFI_EN` | `PC6` | Reset / Enable Wi-Fi module |
| 7 | `WIFI_IO0` | `PC7` | Bootloader strap / Async wake / IRQ |
| 8 | `WIFI_RTS` | `PA8` | Flow-control / Busy handshake |

---

## 2. Embedded Web UI Features (`http://programmer.local` / SoftAP `UniversalProg-XXXX`)

Served directly from the ESP32/Wi-Fi module's flash (single-page HTML/JS, zero external CDN dependencies):

1. **Live Telemetry Bar**: Target `VREF` (mV), `12V_HV` rail status, microSD status, active protocol, batch `PASS / FAIL` counter, and WS2812B status indicator.
2. **Supported IC & Programming Options**:
   - Protocol selector: `SWD`, `JTAG`, `UPDI`, `UPDI + 12V HV`, `SPI Flash`, `AVR ISP`, `I2C EEPROM`.
   - Target presets (`STM32F4/G4`, `ATtiny1616`, `W25Q64`, `24C256`, etc.) pre-filling base address, expected IDCODE, VREF bounds, page size, and I²C address.
   - Option toggles: Mass Erase, CRC32 Verify, Readout Lock (RDP), 12 V HV Unlock, Onboard 4.7 kΩ I²C Pull-ups (`PB9`), Auto-Incrementing Serial #.
3. **Drag-and-Drop Firmware Upload**:
   - Drop a `.bin`, `.elf`, or `.upkg` onto the upload zone (the browser JS extracts `.elf` / builds a valid `ustar` `.upkg` with `manifest.json` + CRC32 on the fly if a raw `.bin`/`.elf` is dropped) and streams it over `USART1` to the microSD root.
4. **One-Click Action Controls** *(mirrors CLI & OLED actions)*:
   - **`Identify`** (read `IDCODE` / JEDEC ID / AVR signature / I²C ACK & target UID)
   - **`Program`** (erase → flash → optional serial inject → verify → append CSV report)
   - **`Verify`** (readback CRC32 without erasing)
   - **`Erase`** (chip/mass erase, optional 12 V HV unlock)
5. **Batch Report Viewer**: Displays the latest CSV report rows live and offers one-click download of `<package>_report.csv`.

---

## 3. STM32 ↔ Wi-Fi Companion Serial Protocol (`USART1`, 921600 8N1)

Simple newline-delimited JSON commands (easy to debug over any serial terminal), plus base64/binary chunk upload for `.upkg` files:

- `{"cmd":"status"}` → `{"ok":true,"vref_mv":3302,"hv12_mv":120,"sd":true,"mode":"SWD","pass":12,"fail":0}`
- `{"cmd":"list"}` → `{"ok":true,"files":["motor_ctrl_v2.upkg"]}`
- `{"cmd":"identify","protocol":"swd","i2c_pullups":false}` → `{"ok":true,"chip_id":"0x2BA01477","uid":"..."}`
- `{"cmd":"program","package":"motor_ctrl_v2.upkg"}` → streams progress events + final CSV report row
- `{"cmd":"verify","package":"motor_ctrl_v2.upkg"}` → `{"ok":true,"crc32":"0x9F2A11C4"}`
- `{"cmd":"erase","protocol":"updi_hv12"}` → `{"ok":true,"duration_ms":340}`
- `{"cmd":"report","package":"motor_ctrl_v2.upkg","last":true}` → returns last CSV line or full CSV stream
- `{"cmd":"upload_begin","file":"app.upkg","size":49152}` → `upload_chunk` → `upload_end`
