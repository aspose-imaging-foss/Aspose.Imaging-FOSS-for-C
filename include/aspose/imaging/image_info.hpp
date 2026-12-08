#pragma once

#include <aspose/imaging/image_format.hpp>
#include <optional>

namespace aspose::imaging {

struct ImageInfo {
    ImageFormat format = ImageFormat::Unknown;
    std::optional<std::int32_t> width{};
    std::optional<std::int32_t> height{};
    std::optional<std::int32_t> bit_depth{};
    std::optional<std::int32_t> frame_count{};
};

// Returns the detected format and any metadata available from the header.
[[nodiscard]] ImageInfo probe(std::span<const std::uint8_t> data) noexcept;

// Borrows the stream. A forward-only stream is buffered from its current position.
[[nodiscard]] ImageInfo probe(std::istream& stream);
[[nodiscard]] ImageInfo probe_file(const std::filesystem::path& path);

} // namespace aspose::imaging
