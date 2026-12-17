#include "crc32.hpp"
#include "elf.hpp"
#include "manifest.hpp"
#include "report.hpp"
#include "tar.hpp"
#include "upkg.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL [line " << line << "]: " << expr << "\n";
        ++g_failures;
    }
}

#define CHECK(x) check(static_cast<bool>(x), #x, __LINE__)

void write_u16_le(std::vector<uint8_t>& buf, size_t off, uint16_t v) {
    buf[off + 0] = static_cast<uint8_t>(v & 0xFFU);
    buf[off + 1] = static_cast<uint8_t>((v >> 8U) & 0xFFU);
}

void write_u32_le(std::vector<uint8_t>& buf, size_t off, uint32_t v) {
    buf[off + 0] = static_cast<uint8_t>(v & 0xFFU);
    buf[off + 1] = static_cast<uint8_t>((v >> 8U) & 0xFFU);
    buf[off + 2] = static_cast<uint8_t>((v >> 16U) & 0xFFU);
    buf[off + 3] = static_cast<uint8_t>((v >> 24U) & 0xFFU);
}

// Construct a minimal valid ELF32 little-endian image with two PT_LOAD segments
// at 0x08000000 (4 bytes) and 0x08000008 (4 bytes), leaving a 4-byte 0xFF gap.
std::vector<uint8_t> make_synthetic_elf32() {
    // 52-byte ELF header + 2 * 32-byte program headers = 116 bytes, payloads at 128 and 132
    std::vector<uint8_t> elf(140, 0);
    elf[0] = 0x7F; elf[1] = 'E'; elf[2] = 'L'; elf[3] = 'F';
    elf[4] = 1; // ELFCLASS32
    elf[5] = 1; // ELFDATA2LSB
    elf[6] = 1; // EV_CURRENT
    write_u16_le(elf, 16, 2);   // ET_EXEC
    write_u16_le(elf, 18, 40);  // EM_ARM
    write_u32_le(elf, 28, 52);  // e_phoff
    write_u16_le(elf, 42, 32);  // e_phentsize
    write_u16_le(elf, 44, 2);   // e_phnum

    // Program header 0: PT_LOAD @ 0x08000000, offset 128, filesz 4
    write_u32_le(elf, 52 + 0, 1);          // PT_LOAD
    write_u32_le(elf, 52 + 4, 128);        // p_offset
    write_u32_le(elf, 52 + 8, 0x08000000); // p_vaddr
    write_u32_le(elf, 52 + 12, 0x08000000);// p_paddr
    write_u32_le(elf, 52 + 16, 4);         // p_filesz

    // Program header 1: PT_LOAD @ 0x08000008, offset 132, filesz 4
    write_u32_le(elf, 84 + 0, 1);          // PT_LOAD
    write_u32_le(elf, 84 + 4, 132);        // p_offset
    write_u32_le(elf, 84 + 8, 0x08000008); // p_vaddr
    write_u32_le(elf, 84 + 12, 0x08000008);// p_paddr
    write_u32_le(elf, 84 + 16, 4);         // p_filesz

    elf[128] = 0x11; elf[129] = 0x22; elf[130] = 0x33; elf[131] = 0x44;
    elf[132] = 0xAA; elf[133] = 0xBB; elf[134] = 0xCC; elf[135] = 0xDD;
    return elf;
}

void test_crc32() {
    const std::string vec = "123456789";
    std::vector<uint8_t> bytes(vec.begin(), vec.end());
    CHECK(up::crc32(bytes) == 0xCBF43926U);

    // Incremental update matches single-shot
    uint32_t c = up::crc32_update(0, std::span<const uint8_t>(bytes.data(), 4));
    c = up::crc32_update(c, std::span<const uint8_t>(bytes.data() + 4, 5));
    CHECK(c == 0xCBF43926U);
}

void test_ustar_roundtrip() {
    std::vector<up::TarEntry> entries;
    entries.push_back({"manifest.json", {'{', '}'}, 0644, 1700000000});
    entries.push_back({"firmware.bin", std::vector<uint8_t>(600, 0x5A), 0644, 1700000000});

    std::string err;
    auto buf = up::write_ustar_buffer(entries, &err);
    CHECK(err.empty());
    CHECK(!buf.empty());
    CHECK(buf.size() % 512 == 0);

    auto parsed = up::read_ustar_buffer(buf);
    CHECK(parsed.ok);
    CHECK(parsed.entries.size() == 2);
    CHECK(parsed.entries[0].name == "manifest.json");
    CHECK(parsed.entries[1].name == "firmware.bin");
    CHECK(parsed.entries[1].data.size() == 600);
    CHECK(parsed.entries[1].data[599] == 0x5A);

    // Corrupt a header byte and verify checksum catches it
    buf[0] = 'X';
    auto bad = up::read_ustar_buffer(buf);
    CHECK(!bad.ok);
}

void test_elf32_extract() {
    auto elf = make_synthetic_elf32();
    CHECK(up::is_elf_buffer(elf));
    auto img = up::extract_elf32_image(elf);
    CHECK(img.ok);
    CHECK(img.base_address == 0x08000000U);
    CHECK(img.data.size() == 12);
    CHECK(img.data[0] == 0x11 && img.data[3] == 0x44);
    CHECK(img.data[4] == 0xFF && img.data[7] == 0xFF); // 0xFF gap fill
    CHECK(img.data[8] == 0xAA && img.data[11] == 0xDD);
}

void test_manifest_roundtrip() {
    up::Manifest m;
    m.name = "motor_ctrl_v2";
    m.protocol = up::Protocol::Swd;
    m.target_family = "stm32g431";
    m.expected_idcode = 0x2BA01477U;
    m.clock_hz = 4000000;
    m.vref_min_mv = 3000;
    m.vref_max_mv = 3600;
    m.serial.enabled = true;
    m.serial.address = 0x0801F800U;
    m.serial.format = "ascii";
    m.serial.prefix = "MC2-";
    m.serial.start = 42;
    m.serial.width = 6;
    m.payload.file = "firmware.bin";
    m.payload.base_address = 0x08000000U;
    m.payload.size = 48128;
    m.payload.crc32 = 0x9F2A11C4U;

    const std::string json = up::manifest_to_json(m);
    auto parsed = up::manifest_from_json(json);
    CHECK(parsed.ok);
    CHECK(parsed.manifest.name == m.name);
    CHECK(parsed.manifest.protocol == up::Protocol::Swd);
    CHECK(parsed.manifest.expected_idcode.has_value());
    CHECK(*parsed.manifest.expected_idcode == 0x2BA01477U);
    CHECK(parsed.manifest.serial.enabled);
    CHECK(parsed.manifest.serial.prefix == "MC2-");
    CHECK(parsed.manifest.serial.start == 42);
    CHECK(parsed.manifest.payload.crc32 == 0x9F2A11C4U);
}

void test_upkg_pack_and_inspect() {
    const auto tmp = std::filesystem::temp_directory_path() / "up_test_pack";
    std::filesystem::create_directories(tmp);
    const auto elf_path = tmp / "app.elf";
    const auto upkg_path = tmp / "app.upkg";

    {
        auto elf = make_synthetic_elf32();
        std::ofstream ofs(elf_path, std::ios::binary);
        ofs.write(reinterpret_cast<const char*>(elf.data()),
                  static_cast<std::streamsize>(elf.size()));
    }

    up::PackOptions opts;
    opts.input_firmware = elf_path;
    opts.output_upkg = upkg_path;
    opts.protocol = up::Protocol::Swd;
    opts.target_family = "stm32f405";
    opts.expected_idcode = 0x2BA01477U;
    opts.serial.enabled = true;
    opts.serial.address = 0x0800F000U;
    opts.serial.prefix = "UP-";

    auto packed = up::pack_upkg(opts);
    CHECK(packed.ok);
    CHECK(packed.input_was_elf);
    CHECK(packed.manifest.payload.size == 12);

    auto inspected = up::inspect_upkg(upkg_path);
    CHECK(inspected.ok);
    CHECK(inspected.actual_payload_size == 12);
    CHECK(inspected.actual_payload_crc32 == packed.manifest.payload.crc32);

    // Corrupt a payload byte inside the .upkg and verify CRC catches it
    {
        std::fstream fs(upkg_path, std::ios::in | std::ios::out | std::ios::binary);
        // Header(512) + manifest(512) + fw header(512) = offset 1536 is firmware.bin byte 0
        fs.seekp(1536);
        char flipped = 0x00;
        fs.write(&flipped, 1);
    }
    auto corrupted = up::inspect_upkg(upkg_path);
    CHECK(!corrupted.ok);

    std::filesystem::remove_all(tmp);
}

void test_report_csv() {
    std::string csv = up::report_csv_header() + "\n";
    up::ReportRow r1{
        "2026-12-17", "13:25:10", "MC2-000001", "PASS", "PROGRAM",
        "motor_ctrl_v2.upkg", "SWD", "STM32G431", "0x2BA01477",
        "003A0021-3132510A-20363851", 3295, false, 0, 1420, "0x9F2A11C4"
    };
    up::ReportRow r2{
        "2026-12-17", "13:25:18", "", "FAIL", "PROGRAM",
        "motor_ctrl_v2.upkg", "SWD", "STM32G431", "0x00000000",
        "", 1200, false, 4, 55, "0x9F2A11C4"
    };
    up::ReportRow r3 = r1;
    r3.time = "13:25:30";
    r3.device_serial = "MC2-000002";

    csv += up::format_report_row(r1) + "\n";
    csv += up::format_report_row(r2) + "\n";
    csv += up::format_report_row(r3) + "\n";

    auto parsed = up::parse_report_csv_string(csv);
    CHECK(parsed.ok);
    CHECK(parsed.rows.size() == 3);

    auto summary = up::summarize_report(parsed.rows);
    CHECK(summary.total_runs == 3);
    CHECK(summary.pass_count == 2);
    CHECK(summary.fail_count == 1);
    CHECK(summary.error_counts[4] == 1);
    CHECK(summary.duplicate_uids.size() == 1);
    CHECK(summary.duplicate_serials.empty());
    CHECK(summary.last_row.has_value());
    CHECK(summary.last_row->device_serial == "MC2-000002");
}

} // namespace

int main() {
    test_crc32();
    test_ustar_roundtrip();
    test_elf32_extract();
    test_manifest_roundtrip();
    test_upkg_pack_and_inspect();
    test_report_csv();

    if (g_failures == 0) {
        std::cout << "All unit tests PASSED.\n";
        return 0;
    }
    std::cerr << g_failures << " test check(s) FAILED.\n";
    return 1;
}
