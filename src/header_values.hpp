#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace aspose::imaging::detail {

// Callers check that the complete field fits before reading it.
inline std::uint16_t le16(std::span<const std::uint8_t> data, std::size_t pos) noexcept {
    return (std::uint16_t{data[pos + 1]} << 8) | data[pos];
}

inline std::uint32_t le32(std::span<const std::uint8_t> data, std::size_t pos) noexcept {
    return (std::uint32_t{le16(data, pos + 2)} << 16) | le16(data, pos);
}

inline std::uint16_t be16(std::span<const std::uint8_t> data, std::size_t pos) noexcept {
    return (std::uint16_t{data[pos]} << 8) | data[pos + 1];
}

inline std::uint32_t be32(std::span<const std::uint8_t> data, std::size_t pos) noexcept {
    return (std::uint32_t{be16(data, pos)} << 16) | be16(data, pos + 2);
}

} // namespace aspose::imaging::detail
