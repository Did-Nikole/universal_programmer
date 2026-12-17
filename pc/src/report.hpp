#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace up {

struct ReportRow {
    std::string date;           // YYYY-MM-DD
    std::string time;           // HH:MM:SS
    std::string device_serial;  // e.g. MC2-000001 (empty if serial versioning disabled)
    std::string status;         // PASS or FAIL
    std::string action;         // PROGRAM, ERASE, VERIFY
    std::string package;        // e.g. motor_ctrl_v2.upkg
    std::string protocol;       // SWD, JTAG, UPDI
    std::string target_family;  // e.g. STM32G431
    std::string chip_id;        // e.g. 0x2BA01477
    std::string device_uid;     // e.g. 003A0021-3132510A-20363851
    uint32_t vref_mv = 0;
    bool hv_pulse = false;
    uint32_t error_code = 0;    // 0-9 matching WS2812B blink codes
    uint32_t duration_ms = 0;
    std::string payload_crc32;  // e.g. 0x9F2A11C4
};

struct ReportParseResult {
    bool ok = false;
    std::string error;
    std::vector<ReportRow> rows;
};

struct ReportSummary {
    size_t total_runs = 0;
    size_t pass_count = 0;
    size_t fail_count = 0;
    double avg_duration_ms = 0.0;
    std::map<uint32_t, size_t> error_counts;
    std::vector<std::string> duplicate_uids;
    std::vector<std::string> duplicate_serials;
    std::optional<ReportRow> last_row;
};

std::string report_csv_header();
std::string format_report_row(const ReportRow& row);
ReportParseResult parse_report_csv_string(const std::string& content);
ReportParseResult parse_report_csv_file(const std::filesystem::path& path);
ReportSummary summarize_report(const std::vector<ReportRow>& rows);
std::string error_code_description(uint32_t code);

} // namespace up
