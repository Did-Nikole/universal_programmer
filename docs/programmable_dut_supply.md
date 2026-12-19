# Future Feature Note: Programmable DUT Voltage Supply (1.1 V – 5.0 V)

*Status: Optional **DNP** (Do Not Populate) footprints included on Rev 1 (`kicad/stm32f429vg/`), with menu and manifest support (`dut_power_mv`) ready.*

## Implemented DNP Architecture — Option A (Buck-Boost + I²C Digipot Feedback)

### 1. Power Stage (True 1.26 V – 5.05 V from USB 4.5 V – 5.5 V, All `DNP`)
- **Regulator (`U17`)**: TI **`TPS63000DRCR`** (`VSON-10`) synchronous buck-boost (`L2` = `2.2 µH` 1210, `C24`/`C25` = `10 µF` 0805).
- **Digital Voltage Control (`U18`)**: Microchip **`MCP4018T-503E/LT`** (`SC-70-6`, 50 kΩ 128-step I²C rheostat at `0x2F` on `I2C1` `PB6`/`PB7`) in series with `R34` (`10 kΩ`) under `R33` (`91 kΩ`) into `FB` (`0.50 V`), giving `1.26 V` (50 kΩ) to `5.05 V` (0 Ω) without conflicting with `PA4`/`PA5` (`TGT_SWDIO`/`TGT_SWCLK`).
- **Closed-Loop Verification**: Measure `TGT_VREF` via the existing `VREF_SENSE` ADC (`PA0`) to calibrate and verify output voltage within ±25 mV before enabling target programming lines.

### 2. Level Shifter Compatibility (Already 1.1 V Ready)
- Rev 1 already uses **TI `SN74LXC1T45DBVR`** (**1.1 V – 5.5 V**, SOT-23-6), so no level-shifter changes are required when populating the DNP DUT supply.

### 3. Protection & Back-Power Interlock (All `DNP`)
- **Current Limit (`U19`)**: **`AP2171WG-7`** (`SOT-23-5`, `EN` = `PE0` with `R35` 10 kΩ pull-down, `/FLG` = `PE1` with `R36` 10 kΩ pull-up).
- **Reverse-Current Blocking (`U20`)**: TI **`LM66100DCKR`** (`SC-70-6`) ideal diode between `V_DUT_SW` and `TGT_VREF`.
- **Firmware Pre-Check**: Read `VREF_SENSE` before enabling `V_DUT`. If `TGT_VREF > 300 mV`, refuse to turn on internal DUT power so the probe never fights an externally powered target.

### 4. `.upkg` & OLED Menu Integration
- `"dut_power_mv": 0` (`0` = external/off, or `1200..5000`) is supported in `manifest.json`, `pc` CLI (`--dut-power-mv`), `stm32f405` firmware, and Web UI Tab 2.
- **`DUT Power`** submenu on the OLED (`OFF (Ext)` / `1.8V (DNP)` / `3.3V (DNP)` / `5.0V (DNP)`), always defaulting to `OFF (Ext)` on boot for safety.
