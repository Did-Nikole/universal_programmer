#include "manifest.hpp"
#include "report.hpp"
#include "upkg.hpp"

#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

void print_usage() {
    std::cout
        << "Universal Programmer CLI v0.1.0\n"
        << "\n"
        << "Usage:\n"
        << "  universal_programmer pack [options]\n"
        << "  universal_programmer inspect <file.upkg>\n"
        << "  universal_programmer report <file_report.csv> [--last]\n"
        << "\n"
        << "Pack options:\n"
        << "  --in <file>            Input firmware (.elf or .bin) [required]\n"
        << "  --out <file.upkg>      Output .upkg archive path [required]\n"
        << "  --protocol <p>         Target protocol: swd | jtag | updi | spi_flash | avr_isp | i2c_eeprom [required]\n"
        << "  --target <family>      Target MCU family (e.g. stm32g431, attiny1616) [required]\n"
        << "  --name <label>         Display name on OLED (defaults to output stem)\n"
        << "  --base <addr>          Override base flash address (hex or dec, e.g. 0x08000000)\n"
        << "  --idcode <hex>         Expected chip IDCODE / signature (e.g. 0x2BA01477)\n"
        << "  --clock <hz>           Target clock frequency in Hz (default: 4000000)\n"
        << "  --vref-min <mv>        Minimum target VREF in mV (default: 1800)\n"
        << "  --vref-max <mv>        Maximum target VREF in mV (default: 5500)\n"
        << "  --dut-power-mv <mv>    Optional DNP DUT supply: 0 (OFF/ext) or 1200..5000 mV\n"
        << "  --hv-updi              Enable 12V high-voltage UPDI unlock pulse\n"
        << "  --i2c-pullups          Enable onboard switchable 4.7k I2C pull-ups (PB9)\n"
        << "  --i2c-addr <hex>       7-bit I2C EEPROM address (default: 0x50)\n"
        << "  --page-size <bytes>    Page write size for SPI Flash / I2C EEPROM (default: 256)\n"
        << "  --no-erase             Disable mass erase before flashing\n"
        << "  --no-verify            Disable post-flash CRC32 verification\n"
        << "  --rdp                  Enable readout protection / lock after verify\n"
        << "  --no-reset             Do not reset target after programming\n"
        << "  --algo <file.bin>      Optional CMSIS flash algorithm binary\n"
        << "  --serial-addr <addr>   Enable serial injection at flash/USERROW address\n"
        << "  --serial-prefix <str>  Serial number prefix (e.g. MC2-)\n"
        << "  --serial-format <fmt>  Serial format: ascii | uint32 (default: ascii)\n"
        << "  --serial-start <n>     Starting serial number (default: 1)\n"
        << "  --serial-end <n>       Optional inclusive stop serial (caps batch to end-start+1)\n"
        << "  --serial-width <n>     Zero-padded numeric width for ascii format (default: 6)\n";
}

int cmd_pack(int argc, char* argv[]) {
    up::PackOptions opts;
    bool has_in = false;
    bool has_out = false;
    bool has_proto = false;

    auto require_value = [&](int& i, const std::string& flag, std::string& out) -> bool {
        if (i + 1 >= argc) {
            std::cerr << "Error: missing value for " << flag << "\n";
            return false;
        }
        out = argv[++i];
        return true;
    };

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        std::string val;
        if (arg == "--in") {
            if (!require_value(i, arg, val)) return 1;
            opts.input_firmware = val;
            has_in = true;
        } else if (arg == "--out") {
            if (!require_value(i, arg, val)) return 1;
            opts.output_upkg = val;
            has_out = true;
        } else if (arg == "--protocol") {
            if (!require_value(i, arg, val)) return 1;
            auto p = up::protocol_from_string(val);
            if (!p) {
                std::cerr << "Error: unknown protocol '" << val << "' (use swd|jtag|updi)\n";
                return 1;
            }
            opts.protocol = *p;
            has_proto = true;
        } else if (arg == "--target") {
            if (!require_value(i, arg, val)) return 1;
            opts.target_family = val;
        } else if (arg == "--name") {
            if (!require_value(i, arg, val)) return 1;
            opts.name = val;
        } else if (arg == "--base") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --base value\n"; return 1; }
            opts.base_address_override = *v;
        } else if (arg == "--idcode") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --idcode value\n"; return 1; }
            opts.expected_idcode = *v;
        } else if (arg == "--clock") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --clock value\n"; return 1; }
            opts.clock_hz = *v;
        } else if (arg == "--vref-min") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --vref-min value\n"; return 1; }
            opts.vref_min_mv = *v;
        } else if (arg == "--vref-max") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --vref-max value\n"; return 1; }
            opts.vref_max_mv = *v;
        } else if (arg == "--dut-power-mv") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --dut-power-mv value\n"; return 1; }
            opts.dut_power_mv = *v;
        } else if (arg == "--hv-updi") {
            opts.hv_updi_unlock = true;
        } else if (arg == "--i2c-pullups") {
            opts.i2c_pullups = true;
        } else if (arg == "--i2c-addr") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v || *v > 0x7FU) { std::cerr << "Error: invalid --i2c-addr (7-bit 0x00..0x7F)\n"; return 1; }
            opts.i2c_addr = *v;
        } else if (arg == "--page-size") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v || *v == 0U) { std::cerr << "Error: invalid --page-size\n"; return 1; }
            opts.page_size = *v;
        } else if (arg == "--no-erase") {
            opts.mass_erase = false;
        } else if (arg == "--no-verify") {
            opts.verify = false;
        } else if (arg == "--rdp") {
            opts.readout_protect = true;
        } else if (arg == "--no-reset") {
            opts.reset_after = false;
        } else if (arg == "--algo") {
            if (!require_value(i, arg, val)) return 1;
            opts.flash_algo_path = val;
        } else if (arg == "--serial-addr") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --serial-addr value\n"; return 1; }
            opts.serial.enabled = true;
            opts.serial.address = *v;
        } else if (arg == "--serial-prefix") {
            if (!require_value(i, arg, val)) return 1;
            opts.serial.prefix = val;
        } else if (arg == "--serial-format") {
            if (!require_value(i, arg, val)) return 1;
            if (val != "ascii" && val != "uint32") {
                std::cerr << "Error: --serial-format must be 'ascii' or 'uint32'\n";
                return 1;
            }
            opts.serial.format = val;
        } else if (arg == "--serial-start") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --serial-start value\n"; return 1; }
            opts.serial.start = *v;
        } else if (arg == "--serial-end") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --serial-end value\n"; return 1; }
            opts.serial.end = *v;
        } else if (arg == "--serial-width") {
            if (!require_value(i, arg, val)) return 1;
            auto v = up::parse_u32(val);
            if (!v) { std::cerr << "Error: invalid --serial-width value\n"; return 1; }
            opts.serial.width = *v;
        } else {
            std::cerr << "Error: unknown option '" << arg << "'\n";
            return 1;
        }
    }

    if (!has_in || !has_out || !has_proto || opts.target_family.empty()) {
        std::cerr << "Error: --in, --out, --protocol, and --target are required.\n";
        return 1;
    }

    auto res = up::pack_upkg(opts);
    if (!res.ok) {
        std::cerr << "Pack failed: " << res.error << "\n";
        return 1;
    }

    std::cout << "Packed " << opts.output_upkg.string() << "\n"
              << "  Source:   " << (res.input_was_elf ? "ELF32" : "RAW BIN") << "\n"
              << "  Name:     " << res.manifest.name << "\n"
              << "  Protocol: " << up::protocol_to_string(res.manifest.protocol)
              << " (" << res.manifest.target_family << ")\n"
              << "  Base:     " << up::format_hex32(res.manifest.payload.base_address) << "\n"
              << "  Size:     " << res.manifest.payload.size << " bytes\n"
              << "  CRC32:    " << up::format_hex32(res.manifest.payload.crc32) << "\n";
    return 0;
}

int cmd_inspect(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: universal_programmer inspect <file.upkg>\n";
        return 1;
    }
    auto res = up::inspect_upkg(argv[2]);
    if (!res.ok) {
        std::cerr << "Inspect FAILED: " << res.error << "\n";
        return 1;
    }

    const auto& m = res.manifest;
    std::cout << "Package OK: " << argv[2] << "\n"
              << "  Name:            " << m.name << "\n"
              << "  Protocol:        " << up::protocol_to_string(m.protocol) << "\n"
              << "  Target Family:   " << m.target_family << "\n";
    if (m.expected_idcode) {
        std::cout << "  Expected IDCODE: " << up::format_hex32(*m.expected_idcode) << "\n";
    }
    std::cout << "  Clock:           " << m.clock_hz << " Hz\n"
              << "  VREF Range:      " << m.vref_min_mv << " - " << m.vref_max_mv << " mV\n"
              << "  Options:         "
              << (m.mass_erase ? "erase " : "")
              << (m.verify ? "verify " : "")
              << (m.hv_updi_unlock ? "hv-updi " : "")
              << (m.readout_protect ? "rdp " : "")
              << (m.reset_after ? "reset" : "") << "\n";
    if (m.serial.enabled) {
        std::cout << "  Serial:          " << m.serial.prefix << "<" << m.serial.format
                  << ", start=" << m.serial.start << ", width=" << m.serial.width
                  << "> @ " << up::format_hex32(m.serial.address) << "\n";
    }
    std::cout << "  Payload:         " << m.payload.file << " @ "
              << up::format_hex32(m.payload.base_address)
              << " (" << res.actual_payload_size << " bytes, CRC32="
              << up::format_hex32(res.actual_payload_crc32) << " VERIFIED)\n";
    if (res.has_flash_algo) {
        std::cout << "  Flash Algo:      " << m.flash_algo_file
                  << " (" << res.flash_algo_size << " bytes)\n";
    }
    return 0;
}

int cmd_report(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: universal_programmer report <file_report.csv> [--last]\n";
        return 1;
    }
    bool last_only = false;
    for (int i = 3; i < argc; ++i) {
        if (std::string(argv[i]) == "--last") {
            last_only = true;
        }
    }

    auto parsed = up::parse_report_csv_file(argv[2]);
    if (!parsed.ok) {
        std::cerr << "Report parse error: " << parsed.error << "\n";
        return 1;
    }

    auto summary = up::summarize_report(parsed.rows);
    if (last_only) {
        if (!summary.last_row) {
            std::cout << "Report has no entries yet.\n";
            return 0;
        }
        const auto& r = *summary.last_row;
        std::cout << "Last Entry:\n"
                  << "  Date/Time: " << r.date << " " << r.time << "\n"
                  << "  Serial:    " << (r.device_serial.empty() ? "(none)" : r.device_serial) << "\n"
                  << "  Status:    " << r.status << " (error " << r.error_code << ": "
                  << up::error_code_description(r.error_code) << ")\n"
                  << "  Action:    " << r.action << " via " << r.protocol
                  << " (" << r.target_family << ")\n"
                  << "  UID:       " << r.device_uid << "\n"
                  << "  VREF:      " << r.vref_mv << " mV\n"
                  << "  Duration:  " << r.duration_ms << " ms\n";
        return 0;
    }

    const double yield_pct = summary.total_runs > 0
        ? (100.0 * static_cast<double>(summary.pass_count) /
           static_cast<double>(summary.total_runs))
        : 0.0;

    std::cout << "Batch Report: " << argv[2] << "\n"
              << "  Total Runs:   " << summary.total_runs << "\n"
              << "  PASS / FAIL:  " << summary.pass_count << " / " << summary.fail_count
              << " (" << std::fixed << std::setprecision(1) << yield_pct << "% yield)\n"
              << "  Avg Duration: " << std::fixed << std::setprecision(0)
              << summary.avg_duration_ms << " ms\n";

    if (!summary.error_counts.empty()) {
        std::cout << "  Errors:\n";
        for (const auto& [code, count] : summary.error_counts) {
            std::cout << "    Code " << code << " (" << up::error_code_description(code)
                      << "): " << count << "\n";
        }
    }
    if (!summary.duplicate_uids.empty()) {
        std::cout << "  Duplicate PASS UIDs (" << summary.duplicate_uids.size() << "):\n";
        for (const auto& uid : summary.duplicate_uids) {
            std::cout << "    " << uid << "\n";
        }
    }
    if (!summary.duplicate_serials.empty()) {
        std::cout << "  WARNING Duplicate PASS Serials (" << summary.duplicate_serials.size() << "):\n";
        for (const auto& sn : summary.duplicate_serials) {
            std::cout << "    " << sn << "\n";
        }
    }
    if (summary.last_row) {
        const auto& r = *summary.last_row;
        std::cout << "  Last Entry:   " << r.date << " " << r.time
                  << " | " << (r.device_serial.empty() ? "-" : r.device_serial)
                  << " | " << r.status << " | " << r.action << "\n";
    }
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
        return 0;
    }

    const std::string cmd = argv[1];
    if (cmd == "-h" || cmd == "--help" || cmd == "help") {
        print_usage();
        return 0;
    }
    if (cmd == "pack") {
        return cmd_pack(argc, argv);
    }
    if (cmd == "inspect") {
        return cmd_inspect(argc, argv);
    }
    if (cmd == "report") {
        return cmd_report(argc, argv);
    }

    std::cerr << "Unknown command: " << cmd << "\n\n";
    print_usage();
    return 1;
}
