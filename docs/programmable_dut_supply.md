# Future Feature Note: Programmable DUT Voltage Supply (1.1 V – 5.0 V)

*Status: Deferred for a future hardware revision (Rev 2).*

## Recommended Architecture — Option A (Buck-Boost + DAC Feedback)

### 1. Power Stage (True 1.1 V – 5.0 V from USB 4.5 V – 5.5 V)
- **Regulator**: Synchronous buck-boost converter such as **TI `TPS63020`** or **`TPS63070`** (handles USB VBUS droop down to 4.5 V while still delivering a true 5.0 V output, and stays cool down to 1.1 V at 200–500 mA).
- **Digital Voltage Control**: 3-resistor summing network into the buck-boost `FB` pin driven by the STM32's built-in **12-bit `DAC1`** (0–3.3 V) or an I²C digital potentiometer (`MCP4551`), giving ~10 mV step resolution.
- **Closed-Loop Verification**: Measure `TGT_VREF` via the existing `VREF_SENSE` ADC (`PA0`) to calibrate and verify output voltage within ±25 mV before enabling target programming lines.

### 2. Level Shifter Compatibility (Already 1.1 V Ready)
- Rev 1 already uses **TI `SN74LXC1T45DBVR`** (**1.1 V – 5.5 V**, SOT-23-6), so no level-shifter changes are required when adding the 1.1 V – 5.0 V programmable DUT supply.

### 3. Protection & Back-Power Interlock
- **Current Limit & Reverse-Current Blocking**: Place a 200–300 mA current-limited load switch (`TPS2553` / `AP22811`) + ideal diode (`LM66100`) between `V_DUT_OUT` and `TGT_VREF`.
- **Firmware Pre-Check**: Read `VREF_SENSE` before enabling `V_DUT`. If `TGT_VREF > 300 mV`, refuse to turn on internal DUT power (`"EXT PWR DETECTED"`) so the probe never fights an externally powered target.

### 4. `.upkg` & OLED Menu Integration
- Add optional `"dut_power_mv": 0` (`0` = external/off, or `1100..5000`) to `manifest.json`.
- Add a **`DUT Power`** submenu on the OLED (`OFF (Ext)` / `1.8V` / `3.3V` / `5.0V` / `Custom`), always defaulting to `OFF` on boot for safety.
