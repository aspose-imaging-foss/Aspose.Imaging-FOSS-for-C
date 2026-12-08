#include <aspose/imaging/async_input.hpp>
#include "input.hpp"

#include <stdexcept>
#include <utility>

namespace aspose::imaging {
namespace {

template<class Read>
auto read_input(const std::shared_ptr<std::istream>& input, const std::stop_token& stop, Read read) {
    if (!input) throw std::invalid_argument("Image input stream is null");
    return read(*input, stop);
}

template<class Read>
auto read_input(const std::filesystem::path& path, const std::stop_token& stop, Read read) {
    auto file = detail::open_file(path);
    return read(file, stop);
}

template<class Input, class Read>
auto launch(Input input, std::stop_token stop, Read read) {
    return std::async(std::launch::async, [stop, read](Input owned) {
        detail::check_stop(stop);
        auto result = read_input(owned, stop, read);
        detail::check_stop(stop);
        return result;
    }, std::move(input));
}
} // namespace

std::future<ImageInfo> probe_async(std::shared_ptr<std::istream> stream, std::stop_token stop) {
    return launch(std::move(stream), std::move(stop), detail::probe_stream);
}

std::future<ImageInfo> probe_file_async(std::filesystem::path path, std::stop_token stop) {
    return launch(std::move(path), std::move(stop), detail::probe_stream);
}

std::future<ImageFormat> detect_format_async(std::shared_ptr<std::istream> stream, std::stop_token stop) {
    return launch(std::move(stream), std::move(stop), detail::detect_stream);
}

std::future<ImageFormat> detect_format_file_async(std::filesystem::path path, std::stop_token stop) {
    return launch(std::move(path), std::move(stop), detail::detect_stream);
}

} // namespace aspose::imaging
