#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace up {

uint32_t crc32_update(uint32_t crc, std::span<const uint8_t> data) noexcept;
uint32_t crc32(std::span<const uint8_t> data) noexcept;

} // namespace up
