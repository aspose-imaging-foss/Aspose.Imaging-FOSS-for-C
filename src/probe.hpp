#pragma once

#include "byte_range.hpp"
#include <aspose/imaging/image_info.hpp>

namespace aspose::imaging::detail {

inline constexpr std::size_t signature_size = 132;
ImageInfo probe_format(Bytes data, ImageFormat format);

} // namespace aspose::imaging::detail
