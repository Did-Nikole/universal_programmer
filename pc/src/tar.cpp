#include "tar.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace up {

namespace {

constexpr size_t kBlockSize = 512;

bool is_zero_block(const uint8_t* block) noexcept {
    for (size_t i = 0; i < kBlockSize; ++i) {
        if (block[i] != 0) {
            return false;
        }
    }
    return true;
}

void write_octal(uint8_t* dst, size_t width, uint64_t value) noexcept {
    std::memset(dst, '0', width);
    if (width == 0) {
        return;
    }
    dst[width - 1] = '\0';
    size_t pos = width - 1;
    while (pos > 0 && value > 0) {
        --pos;
        dst[pos] = static_cast<uint8_t>('0' + (value & 7ULL));
        value >>= 3ULL;
    }
}

bool parse_octal(const uint8_t* src, size_t width, uint64_t& out) noexcept {
    out = 0;
    size_t i = 0;
    while (i < width && (src[i] == ' ' || src[i] == '\0')) {
        ++i;
    }
    bool saw_digit = false;
    for (; i < width; ++i) {
        if (src[i] == '\0' || src[i] == ' ') {
            break;
        }
        if (src[i] < '0' || src[i] > '7') {
            return false;
        }
        saw_digit = true;
        out = (out << 3ULL) | static_cast<uint64_t>(src[i] - '0');
    }
    return saw_digit || out == 0;
}

uint32_t header_checksum(const uint8_t* header) noexcept {
    uint32_t sum = 0;
    for (size_t i = 0; i < kBlockSize; ++i) {
        if (i >= 148 && i < 156) {
            sum += static_cast<uint32_t>(' ');
        } else {
            sum += header[i];
        }
    }
    return sum;
}

} // namespace

std::vector<uint8_t> write_ustar_buffer(const std::vector<TarEntry>& entries,
                                        std::string* error_out) {
    std::vector<uint8_t> out;

    for (const auto& entry : entries) {
        if (entry.name.empty() || entry.name.size() >= 100) {
            if (error_out) {
                *error_out = "TAR entry name must be 1..99 bytes: '" + entry.name + "'";
            }
            return {};
        }

        std::array<uint8_t, kBlockSize> hdr{};
        std::memcpy(hdr.data() + 0, entry.name.data(), entry.name.size());
        write_octal(hdr.data() + 100, 8, entry.mode);
        write_octal(hdr.data() + 108, 8, 0); // uid
        write_octal(hdr.data() + 116, 8, 0); // gid
        write_octal(hdr.data() + 124, 12, entry.data.size());
        write_octal(hdr.data() + 136, 12, entry.mtime);

        // Fill checksum field with spaces prior to calculation
        std::memset(hdr.data() + 148, ' ', 8);

        hdr[156] = '0'; // regular file

        // POSIX ustar magic + version
        std::memcpy(hdr.data() + 257, "ustar", 6);
        hdr[263] = '0';
        hdr[264] = '0';

        const uint32_t csum = header_checksum(hdr.data());
        write_octal(hdr.data() + 148, 7, csum);
        hdr[155] = ' ';

        out.insert(out.end(), hdr.begin(), hdr.end());
        out.insert(out.end(), entry.data.begin(), entry.data.end());

        const size_t rem = entry.data.size() % kBlockSize;
        if (rem != 0) {
            out.insert(out.end(), kBlockSize - rem, 0U);
        }
    }

    // Two 512-byte zero blocks mark end-of-archive
    out.insert(out.end(), kBlockSize * 2, 0U);
    return out;
}

bool write_ustar_file(const std::filesystem::path& path,
                      const std::vector<TarEntry>& entries,
                      std::string* error_out) {
    std::string err;
    const auto buf = write_ustar_buffer(entries, &err);
    if (buf.empty() && !err.empty()) {
        if (error_out) {
            *error_out = err;
        }
        return false;
    }

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        if (error_out) {
            *error_out = "Failed to open output file for writing: " + path.string();
        }
        return false;
    }
    ofs.write(reinterpret_cast<const char*>(buf.data()),
              static_cast<std::streamsize>(buf.size()));
    if (!ofs) {
        if (error_out) {
            *error_out = "Failed writing TAR data to: " + path.string();
        }
        return false;
    }
    return true;
}

TarResult read_ustar_buffer(const std::vector<uint8_t>& buffer) {
    TarResult res;
    if (buffer.size() < kBlockSize || (buffer.size() % kBlockSize) != 0) {
        res.error = "Invalid TAR size (must be non-empty multiple of 512 bytes)";
        return res;
    }

    size_t offset = 0;
    while (offset + kBlockSize <= buffer.size()) {
        const uint8_t* hdr = buffer.data() + offset;
        if (is_zero_block(hdr)) {
            res.ok = true;
            return res;
        }

        // Verify checksum
        uint64_t stored_csum = 0;
        if (!parse_octal(hdr + 148, 8, stored_csum)) {
            res.error = "Corrupt TAR header checksum field at offset " + std::to_string(offset);
            return res;
        }
        const uint32_t calc_csum = header_checksum(hdr);
        if (stored_csum != calc_csum) {
            res.error = "TAR header checksum mismatch at offset " + std::to_string(offset);
            return res;
        }

        // Verify ustar magic if present (allow standard ustar or GNU tar)
        if (std::memcmp(hdr + 257, "ustar", 5) != 0) {
            res.error = "Unsupported TAR format (missing ustar magic) at offset " + std::to_string(offset);
            return res;
        }

        // Extract name (plus optional ustar prefix at offset 345)
        const char* name_ptr = reinterpret_cast<const char*>(hdr + 0);
        const size_t name_len = strnlen(name_ptr, 100);
        std::string name(name_ptr, name_len);

        const char* prefix_ptr = reinterpret_cast<const char*>(hdr + 345);
        const size_t prefix_len = strnlen(prefix_ptr, 155);
        if (prefix_len > 0) {
            name = std::string(prefix_ptr, prefix_len) + "/" + name;
        }

        uint64_t mode = 0644;
        uint64_t size = 0;
        uint64_t mtime = 0;
        if (!parse_octal(hdr + 100, 8, mode) ||
            !parse_octal(hdr + 124, 12, size) ||
            !parse_octal(hdr + 136, 12, mtime)) {
            res.error = "Corrupt TAR metadata fields for entry '" + name + "'";
            return res;
        }

        offset += kBlockSize;
        if (offset + size > buffer.size()) {
            res.error = "Truncated TAR payload for entry '" + name + "'";
            return res;
        }

        const uint8_t typeflag = hdr[156];
        if (typeflag == '0' || typeflag == '\0') {
            TarEntry entry;
            entry.name = std::move(name);
            entry.mode = static_cast<uint32_t>(mode);
            entry.mtime = mtime;
            entry.data.assign(buffer.begin() + static_cast<std::ptrdiff_t>(offset),
                              buffer.begin() + static_cast<std::ptrdiff_t>(offset + size));
            res.entries.push_back(std::move(entry));
        }

        const size_t padded = ((size + kBlockSize - 1) / kBlockSize) * kBlockSize;
        offset += padded;
    }

    res.ok = true;
    return res;
}

TarResult read_ustar_file(const std::filesystem::path& path) {
    TarResult res;
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        res.error = "Failed to open TAR file: " + path.string();
        return res;
    }
    const auto sz = ifs.tellg();
    if (sz < 0) {
        res.error = "Failed to determine file size: " + path.string();
        return res;
    }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    ifs.seekg(0);
    if (sz > 0 && !ifs.read(reinterpret_cast<char*>(buf.data()), sz)) {
        res.error = "Failed reading TAR file: " + path.string();
        return res;
    }
    return read_ustar_buffer(buf);
}

std::optional<TarEntry> find_tar_entry(const std::vector<TarEntry>& entries,
                                       const std::string& name) {
    for (const auto& entry : entries) {
        if (entry.name == name) {
            return entry;
        }
    }
    return std::nullopt;
}

} // namespace up
