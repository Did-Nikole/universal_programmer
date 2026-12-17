#include "crc32.hpp"

#include <array>

namespace up {

namespace {

constexpr std::array<uint32_t, 256> make_crc32_table() noexcept {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit) {
            c = (c & 1U) ? (0xEDB88320U ^ (c >> 1U)) : (c >> 1U);
        }
        table[i] = c;
    }
    return table;
}

constexpr auto kCrc32Table = make_crc32_table();

} // namespace

uint32_t crc32_update(uint32_t crc, std::span<const uint8_t> data) noexcept {
    uint32_t c = ~crc;
    for (uint8_t byte : data) {
        c = kCrc32Table[(c ^ byte) & 0xFFU] ^ (c >> 8U);
    }
    return ~c;
}

uint32_t crc32(std::span<const uint8_t> data) noexcept {
    return crc32_update(0U, data);
}

} // namespace up
