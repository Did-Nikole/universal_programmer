#pragma once

#include "manifest.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace up {

struct PackOptions {
    std::filesystem::path input_firmware;
    std::filesystem::path output_upkg;
    std::optional<std::filesystem::path> flash_algo_path;
    std::string name;
    Protocol protocol = Protocol::Swd;
    std::string target_family;
    std::optional<uint32_t> base_address_override;
    std::optional<uint32_t> expected_idcode;
    uint32_t clock_hz = 4000000;
    uint32_t vref_min_mv = 1800;
    uint32_t vref_max_mv = 5500;
    uint32_t dut_power_mv = 0; // 0 = OFF (external), or 1200..5000 mV
    bool hv_updi_unlock = false;
    bool i2c_pullups = false;
    uint32_t i2c_addr = 0x50;
    uint32_t page_size = 256;
    bool mass_erase = true;
    bool verify = true;
    bool readout_protect = false;
    bool reset_after = true;
    SerialConfig serial;
};

struct PackResult {
    bool ok = false;
    std::string error;
    Manifest manifest;
    bool input_was_elf = false;
};

struct InspectResult {
    bool ok = false;
    std::string error;
    Manifest manifest;
    uint32_t actual_payload_size = 0;
    uint32_t actual_payload_crc32 = 0;
    bool has_flash_algo = false;
    uint32_t flash_algo_size = 0;
};

PackResult pack_upkg(const PackOptions& opts);
InspectResult inspect_upkg(const std::filesystem::path& upkg_path);

} // namespace up
