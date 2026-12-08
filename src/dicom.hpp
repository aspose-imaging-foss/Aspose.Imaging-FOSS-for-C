#pragma once

#include "byte_range.hpp"
#include <aspose/imaging/image_info.hpp>

namespace aspose::imaging::detail {

void read_dicom(Bytes data, ImageInfo& info);

} // namespace aspose::imaging::detail
