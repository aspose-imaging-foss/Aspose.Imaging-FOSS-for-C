#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace aspose::imaging::detail {

inline std::optional<std::int32_t> positive(std::int64_t value) noexcept {
    if (value <= 0 || value > std::numeric_limits<std::int32_t>::max()) return std::nullopt;
    return static_cast<std::int32_t>(value);
}

inline std::string_view chunk_type(std::span<const std::uint8_t> data, std::size_t offset) noexcept {
    return {reinterpret_cast<const char*>(data.data() + offset), 4};
}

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
