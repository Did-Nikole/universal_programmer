#include "upkg.hpp"

#include "crc32.hpp"
#include "elf.hpp"
#include "tar.hpp"

#include <ctime>
#include <fstream>

namespace up {

namespace {

bool read_file_bytes(const std::filesystem::path& path,
                     std::vector<uint8_t>& out,
                     std::string& err) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        err = "Failed to open file: " + path.string();
        return false;
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        err = "File is empty: " + path.string();
        return false;
    }
    out.resize(static_cast<size_t>(sz));
    ifs.seekg(0);
    if (!ifs.read(reinterpret_cast<char*>(out.data()), sz)) {
        err = "Failed reading file: " + path.string();
        return false;
    }
    return true;
}

} // namespace

PackResult pack_upkg(const PackOptions& opts) {
    PackResult res;
    if (opts.target_family.empty()) {
        res.error = "Target family must be specified (--target)";
        return res;
    }
    if (opts.vref_min_mv < 1100 || opts.vref_max_mv > 5600 ||
        opts.vref_min_mv > opts.vref_max_mv) {
        res.error = "Invalid VREF bounds (must satisfy 1100 <= min <= max <= 5600 mV)";
        return res;
    }

    if (opts.dut_power_mv != 0 && (opts.dut_power_mv < 1200 || opts.dut_power_mv > 5000)) {
        res.error = "Invalid --dut-power-mv (must be 0 for OFF or 1200..5000 mV)";
        return res;
    }

    const bool zero_based = (opts.protocol == Protocol::Updi ||
                             opts.protocol == Protocol::SpiFlash ||
                             opts.protocol == Protocol::AvrIsp ||
                             opts.protocol == Protocol::I2cEeprom);
    const uint32_t default_base = opts.base_address_override.value_or(
        zero_based ? 0x00000000U : 0x08000000U);

    auto img = load_firmware_file(opts.input_firmware, default_base);
    if (!img.ok) {
        res.error = img.error;
        return res;
    }
    res.input_was_elf = img.was_elf;

    Manifest m;
    m.format_version = 1;
    m.name = opts.name.empty() ? opts.output_upkg.stem().string() : opts.name;
    m.protocol = opts.protocol;
    m.target_family = opts.target_family;
    m.expected_idcode = opts.expected_idcode;
    m.clock_hz = opts.clock_hz;
    m.vref_min_mv = opts.vref_min_mv;
    m.vref_max_mv = opts.vref_max_mv;
    m.dut_power_mv = opts.dut_power_mv;
    m.hv_updi_unlock = opts.hv_updi_unlock;
    m.i2c_pullups = opts.i2c_pullups;
    m.i2c_addr = opts.i2c_addr;
    m.page_size = opts.page_size;
    m.mass_erase = opts.mass_erase;
    m.verify = opts.verify;
    m.readout_protect = opts.readout_protect;
    m.reset_after = opts.reset_after;
    m.serial = opts.serial;

    m.payload.file = "firmware.bin";
    m.payload.base_address = opts.base_address_override.value_or(img.base_address);
    m.payload.size = static_cast<uint32_t>(img.data.size());
    m.payload.crc32 = crc32(img.data);

    std::vector<TarEntry> entries;
    const uint64_t now = static_cast<uint64_t>(std::time(nullptr));

    std::vector<uint8_t> algo_bytes;
    if (opts.flash_algo_path.has_value()) {
        if (!read_file_bytes(*opts.flash_algo_path, algo_bytes, res.error)) {
            return res;
        }
        m.flash_algo_file = "flash_algo.bin";
    }

    const std::string manifest_json = manifest_to_json(m);

    TarEntry manifest_entry;
    manifest_entry.name = "manifest.json";
    manifest_entry.data.assign(manifest_json.begin(), manifest_json.end());
    manifest_entry.mtime = now;
    entries.push_back(std::move(manifest_entry));

    TarEntry fw_entry;
    fw_entry.name = m.payload.file;
    fw_entry.data = std::move(img.data);
    fw_entry.mtime = now;
    entries.push_back(std::move(fw_entry));

    if (!algo_bytes.empty()) {
        TarEntry algo_entry;
        algo_entry.name = m.flash_algo_file;
        algo_entry.data = std::move(algo_bytes);
        algo_entry.mtime = now;
        entries.push_back(std::move(algo_entry));
    }

    if (!write_ustar_file(opts.output_upkg, entries, &res.error)) {
        return res;
    }

    res.ok = true;
    res.manifest = std::move(m);
    return res;
}

InspectResult inspect_upkg(const std::filesystem::path& upkg_path) {
    InspectResult res;
    auto tar = read_ustar_file(upkg_path);
    if (!tar.ok) {
        res.error = tar.error;
        return res;
    }

    auto manifest_entry = find_tar_entry(tar.entries, "manifest.json");
    if (!manifest_entry) {
        res.error = "Archive is missing 'manifest.json'";
        return res;
    }

    const std::string json_str(manifest_entry->data.begin(), manifest_entry->data.end());
    auto parsed = manifest_from_json(json_str);
    if (!parsed.ok) {
        res.error = parsed.error;
        return res;
    }

    auto fw_entry = find_tar_entry(tar.entries, parsed.manifest.payload.file);
    if (!fw_entry) {
        res.error = "Archive is missing payload file '" + parsed.manifest.payload.file + "'";
        return res;
    }

    res.actual_payload_size = static_cast<uint32_t>(fw_entry->data.size());
    res.actual_payload_crc32 = crc32(fw_entry->data);

    if (res.actual_payload_size != parsed.manifest.payload.size) {
        res.error = "Payload size mismatch (manifest=" +
                    std::to_string(parsed.manifest.payload.size) + ", actual=" +
                    std::to_string(res.actual_payload_size) + ")";
        return res;
    }
    if (res.actual_payload_crc32 != parsed.manifest.payload.crc32) {
        res.error = "Payload CRC32 mismatch (manifest=" +
                    format_hex32(parsed.manifest.payload.crc32) + ", actual=" +
                    format_hex32(res.actual_payload_crc32) + ")";
        return res;
    }

    if (!parsed.manifest.flash_algo_file.empty()) {
        auto algo = find_tar_entry(tar.entries, parsed.manifest.flash_algo_file);
        if (!algo) {
            res.error = "Archive is missing declared flash_algo_file '" +
                        parsed.manifest.flash_algo_file + "'";
            return res;
        }
        res.has_flash_algo = true;
        res.flash_algo_size = static_cast<uint32_t>(algo->data.size());
    }

    res.ok = true;
    res.manifest = std::move(parsed.manifest);
    return res;
}

} // namespace up
