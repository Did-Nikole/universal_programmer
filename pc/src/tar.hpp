#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace up {

struct TarEntry {
    std::string name;
    std::vector<uint8_t> data;
    uint32_t mode = 0644;
    uint64_t mtime = 0;
};

struct TarResult {
    bool ok = false;
    std::string error;
    std::vector<TarEntry> entries;
};

// Write entries into a POSIX ustar TAR byte buffer (512-byte aligned, uncompressed).
std::vector<uint8_t> write_ustar_buffer(const std::vector<TarEntry>& entries,
                                        std::string* error_out = nullptr);

// Write entries directly to a file on disk.
bool write_ustar_file(const std::filesystem::path& path,
                      const std::vector<TarEntry>& entries,
                      std::string* error_out = nullptr);

// Parse a POSIX ustar TAR byte buffer.
TarResult read_ustar_buffer(const std::vector<uint8_t>& buffer);

// Read and parse a POSIX ustar TAR file from disk.
TarResult read_ustar_file(const std::filesystem::path& path);

// Find an entry by exact filename.
std::optional<TarEntry> find_tar_entry(const std::vector<TarEntry>& entries,
                                       const std::string& name);

} // namespace up
