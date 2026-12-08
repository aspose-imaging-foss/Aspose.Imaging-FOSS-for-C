#pragma once

#include "byte_range.hpp"
#include <aspose/imaging/image_info.hpp>

namespace aspose::imaging::detail {

void read_tiff(Bytes data, ImageInfo& info);
void read_djvu(Bytes data, ImageInfo& info);

} // namespace aspose::imaging::detail
