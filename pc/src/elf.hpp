#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace up {

struct FirmwareImage {
    bool ok = false;
    std::string error;
    uint32_t base_address = 0;
    std::vector<uint8_t> data;
    bool was_elf = false;
};

// Returns true if buffer starts with the 4-byte ELF magic (0x7F 'E' 'L' 'F').
bool is_elf_buffer(const std::vector<uint8_t>& buf) noexcept;

// Extract a flat binary image from a 32-bit little-endian ELF buffer (ARM/AVR).
// Gaps between PT_LOAD segments are filled with fill_byte (default 0xFF).
FirmwareImage extract_elf32_image(const std::vector<uint8_t>& elf_bytes,
                                  uint8_t fill_byte = 0xFF);

// Load either an ELF32 or raw .bin file from disk.
// If it is a raw .bin file, default_base_address is used.
FirmwareImage load_firmware_file(const std::filesystem::path& path,
                                 uint32_t default_base_address = 0x08000000);

} // namespace up
