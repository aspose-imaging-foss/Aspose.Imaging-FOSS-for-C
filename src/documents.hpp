#pragma once

#include <aspose/imaging/image_info.hpp>

namespace aspose::imaging::detail {

void read_tiff(std::span<const std::uint8_t> data, ImageInfo& info) noexcept;
void read_djvu(std::span<const std::uint8_t> data, ImageInfo& info) noexcept;

} // namespace aspose::imaging::detail
