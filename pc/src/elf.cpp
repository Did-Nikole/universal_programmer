#include "elf.hpp"

#include <algorithm>
#include <fstream>
#include <limits>

namespace up {

namespace {

uint16_t read_u16_le(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8U);
}

uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

struct LoadSegment {
    uint32_t paddr = 0;
    uint32_t file_offset = 0;
    uint32_t file_size = 0;
};

constexpr uint32_t kPtLoad = 1U;
constexpr size_t kMaxFlatImageBytes = 32U * 1024U * 1024U; // 32 MiB sanity cap

} // namespace

bool is_elf_buffer(const std::vector<uint8_t>& buf) noexcept {
    return buf.size() >= 4 &&
           buf[0] == 0x7FU && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F';
}

FirmwareImage extract_elf32_image(const std::vector<uint8_t>& elf_bytes,
                                  uint8_t fill_byte) {
    FirmwareImage out;
    out.was_elf = true;

    if (elf_bytes.size() < 52 || !is_elf_buffer(elf_bytes)) {
        out.error = "Not a valid ELF32 file (header too small or bad magic)";
        return out;
    }

    const uint8_t ei_class = elf_bytes[4]; // 1 = ELFCLASS32
    const uint8_t ei_data = elf_bytes[5];  // 1 = ELFDATA2LSB
    if (ei_class != 1U || ei_data != 1U) {
        out.error = "Only 32-bit little-endian ELF files (ARM/AVR) are supported";
        return out;
    }

    const uint32_t e_phoff = read_u32_le(elf_bytes.data() + 28);
    const uint16_t e_phentsize = read_u16_le(elf_bytes.data() + 42);
    const uint16_t e_phnum = read_u16_le(elf_bytes.data() + 44);

    if (e_phnum == 0 || e_phentsize < 32) {
        out.error = "ELF file has no valid program headers";
        return out;
    }

    const uint64_t ph_end = static_cast<uint64_t>(e_phoff) +
                            static_cast<uint64_t>(e_phentsize) * e_phnum;
    if (ph_end > elf_bytes.size()) {
        out.error = "ELF program header table exceeds file size";
        return out;
    }

    std::vector<LoadSegment> segs;
    for (uint16_t i = 0; i < e_phnum; ++i) {
        const uint8_t* ph = elf_bytes.data() + e_phoff + static_cast<size_t>(i) * e_phentsize;
        const uint32_t p_type = read_u32_le(ph + 0);
        const uint32_t p_offset = read_u32_le(ph + 4);
        const uint32_t p_vaddr = read_u32_le(ph + 8);
        const uint32_t p_paddr = read_u32_le(ph + 12);
        const uint32_t p_filesz = read_u32_le(ph + 16);

        if (p_type != kPtLoad || p_filesz == 0) {
            continue;
        }
        if (static_cast<uint64_t>(p_offset) + p_filesz > elf_bytes.size()) {
            out.error = "ELF PT_LOAD segment exceeds file bounds";
            return out;
        }
        // Use p_paddr (LMA) when non-zero; fall back to p_vaddr if p_paddr is 0 and vaddr isn't.
        const uint32_t addr = (p_paddr != 0 || p_vaddr == 0) ? p_paddr : p_vaddr;
        segs.push_back(LoadSegment{addr, p_offset, p_filesz});
    }

    if (segs.empty()) {
        out.error = "ELF file contains no non-empty PT_LOAD segments";
        return out;
    }

    uint32_t min_addr = std::numeric_limits<uint32_t>::max();
    uint64_t max_end = 0;
    for (const auto& s : segs) {
        min_addr = std::min(min_addr, s.paddr);
        max_end = std::max(max_end, static_cast<uint64_t>(s.paddr) + s.file_size);
    }

    const uint64_t span = max_end - min_addr;
    if (span == 0 || span > kMaxFlatImageBytes) {
        out.error = "ELF PT_LOAD address span is too large for a flat binary image";
        return out;
    }

    out.base_address = min_addr;
    out.data.assign(static_cast<size_t>(span), fill_byte);
    for (const auto& s : segs) {
        const size_t dst_off = static_cast<size_t>(s.paddr - min_addr);
        std::copy_n(elf_bytes.begin() + static_cast<std::ptrdiff_t>(s.file_offset),
                    s.file_size,
                    out.data.begin() + static_cast<std::ptrdiff_t>(dst_off));
    }

    out.ok = true;
    return out;
}

FirmwareImage load_firmware_file(const std::filesystem::path& path,
                                 uint32_t default_base_address) {
    FirmwareImage out;
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        out.error = "Failed to open firmware file: " + path.string();
        return out;
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        out.error = "Firmware file is empty: " + path.string();
        return out;
    }
    std::vector<uint8_t> raw(static_cast<size_t>(sz));
    ifs.seekg(0);
    if (!ifs.read(reinterpret_cast<char*>(raw.data()), sz)) {
        out.error = "Failed reading firmware file: " + path.string();
        return out;
    }

    if (is_elf_buffer(raw)) {
        return extract_elf32_image(raw);
    }

    out.ok = true;
    out.was_elf = false;
    out.base_address = default_base_address;
    out.data = std::move(raw);
    return out;
}

} // namespace up
