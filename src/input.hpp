#pragma once

#include <aspose/imaging/image_info.hpp>

#include <fstream>
#include <stop_token>
#include <system_error>

namespace aspose::imaging::detail {

inline void check_stop(const std::stop_token& stop) {
    if (stop.stop_requested()) throw std::system_error(std::make_error_code(std::errc::operation_canceled));
}

std::ifstream open_file(const std::filesystem::path& path);
ImageInfo probe_stream(std::istream& stream, const std::stop_token& stop);
ImageFormat detect_stream(std::istream& stream, const std::stop_token& stop);

} // namespace aspose::imaging::detail
