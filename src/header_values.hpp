#pragma once

#include "byte_range.hpp"

#include <array>
#include <limits>
#include <optional>
#include <string_view>

namespace aspose::imaging::detail {

inline std::optional<std::int32_t> positive(std::int64_t value) noexcept {
    if (value <= 0 || value > std::numeric_limits<std::int32_t>::max()) return std::nullopt;
    return static_cast<std::int32_t>(value);
}

struct ChunkType {
    std::array<std::uint8_t, 4> bytes;
    bool operator==(std::string_view type) const noexcept {
        return std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()) == type;
    }
};

inline ChunkType chunk_type(Bytes data, std::uint64_t offset) {
    ChunkType type;
    data.read(offset, type.bytes);
    return type;
}

inline std::uint16_t le16(Bytes data, std::uint64_t pos) {
    std::array<std::uint8_t, 2> b;
    data.read(pos, b);
    return (std::uint16_t{b[1]} << 8) | b[0];
}

inline std::uint32_t le32(Bytes data, std::uint64_t pos) {
    std::array<std::uint8_t, 4> b;
    data.read(pos, b);
    return (std::uint32_t{b[3]} << 24) | (std::uint32_t{b[2]} << 16) |
           (std::uint32_t{b[1]} << 8) | b[0];
}

inline std::uint16_t be16(Bytes data, std::uint64_t pos) {
    std::array<std::uint8_t, 2> b;
    data.read(pos, b);
    return (std::uint16_t{b[0]} << 8) | b[1];
}

inline std::uint32_t be32(Bytes data, std::uint64_t pos) {
    std::array<std::uint8_t, 4> b;
    data.read(pos, b);
    return (std::uint32_t{b[0]} << 24) | (std::uint32_t{b[1]} << 16) |
           (std::uint32_t{b[2]} << 8) | b[3];
}

} // namespace aspose::imaging::detail
