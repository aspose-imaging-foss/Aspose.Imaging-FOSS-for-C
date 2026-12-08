#pragma once

#include <aspose/imaging/image_info.hpp>

#include <future>
#include <memory>
#include <stop_token>

namespace aspose::imaging {

// Each operation runs on a worker and retains its input until it finishes.
// Cancellation is cooperative. get() reports std::errc::operation_canceled via std::system_error.
[[nodiscard]] std::future<ImageInfo> probe_async(std::shared_ptr<std::istream> stream,
                                                 std::stop_token stop = {});
[[nodiscard]] std::future<ImageInfo> probe_file_async(std::filesystem::path path,
                                                      std::stop_token stop = {});
[[nodiscard]] std::future<ImageFormat> detect_format_async(std::shared_ptr<std::istream> stream,
                                                           std::stop_token stop = {});
[[nodiscard]] std::future<ImageFormat> detect_format_file_async(std::filesystem::path path,
                                                                std::stop_token stop = {});

} // namespace aspose::imaging
