#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace up {

enum class Protocol {
    Swd,
    Jtag,
    Updi,
    SpiFlash,
    AvrIsp,
    I2cEeprom,
};

std::string protocol_to_string(Protocol p);
std::optional<Protocol> protocol_from_string(const std::string& s);

struct SerialConfig {
    bool enabled = false;
    uint32_t address = 0;
    std::string format = "ascii"; // "ascii" or "uint32"
    std::string prefix;
    uint32_t start = 1;
    std::optional<uint32_t> end; // optional inclusive stop serial (max count = end - start + 1)
    uint32_t width = 6;
};

struct PayloadConfig {
    std::string file = "firmware.bin";
    uint32_t base_address = 0x08000000;
    uint32_t size = 0;
    uint32_t crc32 = 0;
};

struct Manifest {
    uint32_t format_version = 1;
    std::string name;
    Protocol protocol = Protocol::Swd;
    std::string target_family;
    std::optional<uint32_t> expected_idcode;
    uint32_t clock_hz = 4000000;
    uint32_t vref_min_mv = 1800;
    uint32_t vref_max_mv = 5500;
    uint32_t dut_power_mv = 0; // 0 = OFF (external power), or 1200..5000 mV (optional DNP supply)
    bool hv_updi_unlock = false;
    bool i2c_pullups = false;
    uint32_t i2c_addr = 0x50;
    uint32_t page_size = 256;
    bool mass_erase = true;
    bool verify = true;
    bool readout_protect = false;
    bool reset_after = true;
    SerialConfig serial;
    PayloadConfig payload;
    std::string flash_algo_file; // optional, e.g. "flash_algo.bin"
};

struct ManifestParseResult {
    bool ok = false;
    std::string error;
    Manifest manifest;
};

std::string format_hex32(uint32_t value);
std::optional<uint32_t> parse_u32(const std::string& s);

std::string manifest_to_json(const Manifest& m);
ManifestParseResult manifest_from_json(const std::string& json);

} // namespace up
