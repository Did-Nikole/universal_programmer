#include "manifest.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <variant>

namespace up {

namespace {

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 4);
    for (char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

// Minimal recursive-descent JSON value/parser for manifest.json
struct JsonValue;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
    std::variant<std::nullptr_t, bool, int64_t, std::string, JsonObject> val;

    bool is_object() const { return std::holds_alternative<JsonObject>(val); }
    bool is_string() const { return std::holds_alternative<std::string>(val); }
    bool is_bool() const { return std::holds_alternative<bool>(val); }
    bool is_int() const { return std::holds_alternative<int64_t>(val); }

    const JsonObject& as_object() const { return std::get<JsonObject>(val); }
    const std::string& as_string() const { return std::get<std::string>(val); }
    bool as_bool() const { return std::get<bool>(val); }
    int64_t as_int() const { return std::get<int64_t>(val); }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& src) : src_(src) {}

    bool parse(JsonValue& out, std::string& err) {
        skip_ws();
        if (!parse_value(out, err)) {
            return false;
        }
        skip_ws();
        if (pos_ != src_.size()) {
            err = "Unexpected trailing characters in JSON";
            return false;
        }
        return true;
    }

private:
    void skip_ws() {
        while (pos_ < src_.size() &&
               std::isspace(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
    }

    bool match(char c) {
        skip_ws();
        if (pos_ < src_.size() && src_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool parse_value(JsonValue& out, std::string& err) {
        skip_ws();
        if (pos_ >= src_.size()) {
            err = "Unexpected end of JSON";
            return false;
        }
        char c = src_[pos_];
        if (c == '{') return parse_object(out, err);
        if (c == '"') {
            std::string s;
            if (!parse_string(s, err)) return false;
            out.val = std::move(s);
            return true;
        }
        if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out.val = true;
            return true;
        }
        if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out.val = false;
            return true;
        }
        if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out.val = nullptr;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parse_int(out, err);
        }
        err = std::string("Unexpected JSON token starting with '") + c + "'";
        return false;
    }

    bool parse_object(JsonValue& out, std::string& err) {
        if (!match('{')) {
            err = "Expected '{'";
            return false;
        }
        JsonObject obj;
        if (match('}')) {
            out.val = std::move(obj);
            return true;
        }
        while (true) {
            skip_ws();
            std::string key;
            if (!parse_string(key, err)) return false;
            if (!match(':')) {
                err = "Expected ':' after key '" + key + "'";
                return false;
            }
            JsonValue v;
            if (!parse_value(v, err)) return false;
            obj[std::move(key)] = std::move(v);
            if (match('}')) break;
            if (!match(',')) {
                err = "Expected ',' or '}' in JSON object";
                return false;
            }
        }
        out.val = std::move(obj);
        return true;
    }

    bool parse_string(std::string& out, std::string& err) {
        skip_ws();
        if (pos_ >= src_.size() || src_[pos_] != '"') {
            err = "Expected '\"' for string";
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= src_.size()) {
                    err = "Unterminated escape sequence";
                    return false;
                }
                char esc = src_[pos_++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated JSON string";
        return false;
    }

    bool parse_int(JsonValue& out, std::string& err) {
        skip_ws();
        const size_t start = pos_;
        if (pos_ < src_.size() && src_[pos_] == '-') ++pos_;
        while (pos_ < src_.size() &&
               std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
        if (pos_ == start || (pos_ == start + 1 && src_[start] == '-')) {
            err = "Invalid integer in JSON";
            return false;
        }
        try {
            out.val = static_cast<int64_t>(std::stoll(src_.substr(start, pos_ - start)));
            return true;
        } catch (...) {
            err = "Integer out of range in JSON";
            return false;
        }
    }

    const std::string& src_;
    size_t pos_ = 0;
};

bool get_u32_field(const JsonObject& obj, const std::string& key, uint32_t& out) {
    auto it = obj.find(key);
    if (it == obj.end()) return false;
    if (it->second.is_int() && it->second.as_int() >= 0) {
        out = static_cast<uint32_t>(it->second.as_int());
        return true;
    }
    if (it->second.is_string()) {
        if (auto parsed = parse_u32(it->second.as_string())) {
            out = *parsed;
            return true;
        }
    }
    return false;
}

bool get_bool_field(const JsonObject& obj, const std::string& key, bool& out) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->second.is_bool()) return false;
    out = it->second.as_bool();
    return true;
}

bool get_string_field(const JsonObject& obj, const std::string& key, std::string& out) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->second.is_string()) return false;
    out = it->second.as_string();
    return true;
}

} // namespace

std::string protocol_to_string(Protocol p) {
    switch (p) {
        case Protocol::Swd: return "swd";
        case Protocol::Jtag: return "jtag";
        case Protocol::Updi: return "updi";
        case Protocol::SpiFlash: return "spi_flash";
        case Protocol::AvrIsp: return "avr_isp";
        case Protocol::I2cEeprom: return "i2c_eeprom";
    }
    return "swd";
}

std::optional<Protocol> protocol_from_string(const std::string& s) {
    std::string lower = s;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lower == "swd") return Protocol::Swd;
    if (lower == "jtag") return Protocol::Jtag;
    if (lower == "updi") return Protocol::Updi;
    if (lower == "spi_flash" || lower == "spi") return Protocol::SpiFlash;
    if (lower == "avr_isp" || lower == "isp") return Protocol::AvrIsp;
    if (lower == "i2c_eeprom" || lower == "i2c") return Protocol::I2cEeprom;
    return std::nullopt;
}

std::string format_hex32(uint32_t value) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08X", value);
    return std::string(buf);
}

std::optional<uint32_t> parse_u32(const std::string& s) {
    if (s.empty()) return std::nullopt;
    char* end = nullptr;
    unsigned long long val = std::strtoull(s.c_str(), &end, 0);
    if (end == s.c_str() || *end != '\0' || val > 0xFFFFFFFFULL) {
        return std::nullopt;
    }
    return static_cast<uint32_t>(val);
}

std::string manifest_to_json(const Manifest& m) {
    std::ostringstream os;
    os << "{\n";
    os << "  \"format_version\": " << m.format_version << ",\n";
    os << "  \"name\": \"" << json_escape(m.name) << "\",\n";
    os << "  \"protocol\": \"" << protocol_to_string(m.protocol) << "\",\n";
    os << "  \"target_family\": \"" << json_escape(m.target_family) << "\",\n";
    if (m.expected_idcode.has_value()) {
        os << "  \"expected_idcode\": \"" << format_hex32(*m.expected_idcode) << "\",\n";
    }
    os << "  \"clock_hz\": " << m.clock_hz << ",\n";
    os << "  \"vref_min_mv\": " << m.vref_min_mv << ",\n";
    os << "  \"vref_max_mv\": " << m.vref_max_mv << ",\n";
    os << "  \"dut_power_mv\": " << m.dut_power_mv << ",\n";
    os << "  \"hv_updi_unlock\": " << (m.hv_updi_unlock ? "true" : "false") << ",\n";
    os << "  \"i2c_pullups\": " << (m.i2c_pullups ? "true" : "false") << ",\n";
    os << "  \"i2c_addr\": \"" << format_hex32(m.i2c_addr) << "\",\n";
    os << "  \"page_size\": " << m.page_size << ",\n";
    os << "  \"mass_erase\": " << (m.mass_erase ? "true" : "false") << ",\n";
    os << "  \"verify\": " << (m.verify ? "true" : "false") << ",\n";
    os << "  \"readout_protect\": " << (m.readout_protect ? "true" : "false") << ",\n";
    os << "  \"reset_after\": " << (m.reset_after ? "true" : "false") << ",\n";
    if (!m.flash_algo_file.empty()) {
        os << "  \"flash_algo_file\": \"" << json_escape(m.flash_algo_file) << "\",\n";
    }
    os << "  \"serial\": {\n";
    os << "    \"enabled\": " << (m.serial.enabled ? "true" : "false") << ",\n";
    os << "    \"address\": \"" << format_hex32(m.serial.address) << "\",\n";
    os << "    \"format\": \"" << json_escape(m.serial.format) << "\",\n";
    os << "    \"prefix\": \"" << json_escape(m.serial.prefix) << "\",\n";
    os << "    \"start\": " << m.serial.start << ",\n";
    if (m.serial.end.has_value()) {
        os << "    \"end\": " << *m.serial.end << ",\n";
    }
    os << "    \"width\": " << m.serial.width << "\n";
    os << "  },\n";
    os << "  \"payload\": {\n";
    os << "    \"file\": \"" << json_escape(m.payload.file) << "\",\n";
    os << "    \"base_address\": \"" << format_hex32(m.payload.base_address) << "\",\n";
    os << "    \"size\": " << m.payload.size << ",\n";
    os << "    \"crc32\": \"" << format_hex32(m.payload.crc32) << "\"\n";
    os << "  }\n";
    os << "}\n";
    return os.str();
}

ManifestParseResult manifest_from_json(const std::string& json) {
    ManifestParseResult res;
    JsonValue root;
    JsonParser parser(json);
    if (!parser.parse(root, res.error)) {
        return res;
    }
    if (!root.is_object()) {
        res.error = "manifest.json root must be a JSON object";
        return res;
    }

    const auto& obj = root.as_object();
    Manifest m;
    if (!get_u32_field(obj, "format_version", m.format_version) || m.format_version != 1) {
        res.error = "Unsupported or missing format_version (expected 1)";
        return res;
    }
    if (!get_string_field(obj, "name", m.name) || m.name.empty()) {
        res.error = "Missing required 'name' field in manifest.json";
        return res;
    }

    std::string proto_str;
    if (!get_string_field(obj, "protocol", proto_str)) {
        res.error = "Missing required 'protocol' field in manifest.json";
        return res;
    }
    auto proto = protocol_from_string(proto_str);
    if (!proto) {
        res.error = "Unknown protocol in manifest.json: " + proto_str;
        return res;
    }
    m.protocol = *proto;

    if (!get_string_field(obj, "target_family", m.target_family) || m.target_family.empty()) {
        res.error = "Missing required 'target_family' field in manifest.json";
        return res;
    }

    uint32_t idcode = 0;
    if (get_u32_field(obj, "expected_idcode", idcode)) {
        m.expected_idcode = idcode;
    }
    get_u32_field(obj, "clock_hz", m.clock_hz);
    get_u32_field(obj, "vref_min_mv", m.vref_min_mv);
    get_u32_field(obj, "vref_max_mv", m.vref_max_mv);
    get_u32_field(obj, "dut_power_mv", m.dut_power_mv);
    get_bool_field(obj, "hv_updi_unlock", m.hv_updi_unlock);
    get_bool_field(obj, "i2c_pullups", m.i2c_pullups);
    get_u32_field(obj, "i2c_addr", m.i2c_addr);
    get_u32_field(obj, "page_size", m.page_size);
    get_bool_field(obj, "mass_erase", m.mass_erase);
    get_bool_field(obj, "verify", m.verify);
    get_bool_field(obj, "readout_protect", m.readout_protect);
    get_bool_field(obj, "reset_after", m.reset_after);
    get_string_field(obj, "flash_algo_file", m.flash_algo_file);

    if (auto it = obj.find("serial"); it != obj.end() && it->second.is_object()) {
        const auto& s = it->second.as_object();
        get_bool_field(s, "enabled", m.serial.enabled);
        get_u32_field(s, "address", m.serial.address);
        get_string_field(s, "format", m.serial.format);
        get_string_field(s, "prefix", m.serial.prefix);
        get_u32_field(s, "start", m.serial.start);
        uint32_t end_val = 0;
        if (get_u32_field(s, "end", end_val)) {
            m.serial.end = end_val;
        }
        get_u32_field(s, "width", m.serial.width);
    }

    auto pit = obj.find("payload");
    if (pit == obj.end() || !pit->second.is_object()) {
        res.error = "Missing required 'payload' object in manifest.json";
        return res;
    }
    const auto& p = pit->second.as_object();
    if (!get_string_field(p, "file", m.payload.file) || m.payload.file.empty()) {
        res.error = "Missing required 'payload.file' in manifest.json";
        return res;
    }
    if (!get_u32_field(p, "base_address", m.payload.base_address) ||
        !get_u32_field(p, "size", m.payload.size) ||
        !get_u32_field(p, "crc32", m.payload.crc32)) {
        res.error = "Missing or invalid payload base_address/size/crc32 in manifest.json";
        return res;
    }

    res.ok = true;
    res.manifest = std::move(m);
    return res;
}

} // namespace up
