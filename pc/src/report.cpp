#include "report.hpp"

#include <fstream>
#include <set>
#include <sstream>

namespace up {

namespace {

std::vector<std::string> split_csv_line(const std::string& line) {
    std::vector<std::string> cols;
    std::string cur;
    for (char c : line) {
        if (c == '\r') continue;
        if (c == ',') {
            cols.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    cols.push_back(cur);
    return cols;
}

bool parse_uint(const std::string& s, uint32_t& out) {
    if (s.empty()) {
        out = 0;
        return true;
    }
    char* end = nullptr;
    unsigned long val = std::strtoul(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    out = static_cast<uint32_t>(val);
    return true;
}

} // namespace

std::string report_csv_header() {
    return "date,time,device_serial,status,action,package,protocol,"
           "target_family,chip_id,device_uid,vref_mv,hv_pulse,"
           "error_code,duration_ms,payload_crc32";
}

std::string format_report_row(const ReportRow& row) {
    std::ostringstream os;
    os << row.date << ','
       << row.time << ','
       << row.device_serial << ','
       << row.status << ','
       << row.action << ','
       << row.package << ','
       << row.protocol << ','
       << row.target_family << ','
       << row.chip_id << ','
       << row.device_uid << ','
       << row.vref_mv << ','
       << (row.hv_pulse ? 1 : 0) << ','
       << row.error_code << ','
       << row.duration_ms << ','
       << row.payload_crc32;
    return os.str();
}

ReportParseResult parse_report_csv_string(const std::string& content) {
    ReportParseResult res;
    std::istringstream is(content);
    std::string line;
    size_t line_num = 0;
    bool saw_header = false;

    while (std::getline(is, line)) {
        ++line_num;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) continue;

        if (!saw_header) {
            saw_header = true;
            if (line == report_csv_header()) {
                continue;
            }
            res.error = "Unexpected CSV header on line 1 (expected '" +
                        report_csv_header() + "')";
            return res;
        }

        const auto cols = split_csv_line(line);
        if (cols.size() != 15) {
            res.error = "Invalid column count on line " + std::to_string(line_num) +
                        " (expected 15, got " + std::to_string(cols.size()) + ")";
            return res;
        }

        ReportRow row;
        row.date = cols[0];
        row.time = cols[1];
        row.device_serial = cols[2];
        row.status = cols[3];
        row.action = cols[4];
        row.package = cols[5];
        row.protocol = cols[6];
        row.target_family = cols[7];
        row.chip_id = cols[8];
        row.device_uid = cols[9];
        uint32_t hv_int = 0;
        if (!parse_uint(cols[10], row.vref_mv) ||
            !parse_uint(cols[11], hv_int) ||
            !parse_uint(cols[12], row.error_code) ||
            !parse_uint(cols[13], row.duration_ms)) {
            res.error = "Invalid numeric field on line " + std::to_string(line_num);
            return res;
        }
        row.hv_pulse = (hv_int != 0);
        row.payload_crc32 = cols[14];
        res.rows.push_back(std::move(row));
    }

    if (!saw_header) {
        res.error = "CSV file is empty";
        return res;
    }

    res.ok = true;
    return res;
}

ReportParseResult parse_report_csv_file(const std::filesystem::path& path) {
    ReportParseResult res;
    std::ifstream ifs(path);
    if (!ifs) {
        res.error = "Failed to open CSV report: " + path.string();
        return res;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return parse_report_csv_string(ss.str());
}

ReportSummary summarize_report(const std::vector<ReportRow>& rows) {
    ReportSummary s;
    s.total_runs = rows.size();
    if (rows.empty()) {
        return s;
    }

    uint64_t total_ms = 0;
    std::set<std::string> seen_uids;
    std::set<std::string> dup_uids;
    std::set<std::string> seen_serials;
    std::set<std::string> dup_serials;

    for (const auto& r : rows) {
        if (r.status == "PASS") {
            ++s.pass_count;
            if (!r.device_uid.empty() && !seen_uids.insert(r.device_uid).second) {
                dup_uids.insert(r.device_uid);
            }
            if (!r.device_serial.empty() && !seen_serials.insert(r.device_serial).second) {
                dup_serials.insert(r.device_serial);
            }
        } else {
            ++s.fail_count;
            ++s.error_counts[r.error_code];
        }
        total_ms += r.duration_ms;
    }

    s.avg_duration_ms = static_cast<double>(total_ms) / static_cast<double>(rows.size());
    s.duplicate_uids.assign(dup_uids.begin(), dup_uids.end());
    s.duplicate_serials.assign(dup_serials.begin(), dup_serials.end());
    s.last_row = rows.back();
    return s;
}

std::string error_code_description(uint32_t code) {
    switch (code) {
        case 0: return "OK";
        case 1: return "Self-test failure";
        case 2: return "microSD card missing or I/O error";
        case 3: return "Invalid .upkg archive or CRC mismatch";
        case 4: return "Target VREF out of bounds";
        case 5: return "12V HV UPDI boost rail fault";
        case 6: return "Target not detected / connect timeout";
        case 7: return "Target IDCODE mismatch";
        case 8: return "Flash erase or write failure";
        case 9: return "Post-flash CRC32 verification failed";
        default: return "Unknown error";
    }
}

} // namespace up
