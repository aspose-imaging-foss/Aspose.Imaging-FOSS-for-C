#include <aspose/imaging/async_input.hpp>

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {
using namespace aspose::imaging;

struct Expected {
    int detected, format, width, height, depth, frames;

    void check(ImageFormat actual, const char* api) const {
        if (static_cast<int>(actual) != detected) throw std::runtime_error(api);
    }

    void check(const ImageInfo& actual, const char* api) const {
        if (static_cast<int>(actual.format) != format || actual.width.value_or(-1) != width ||
            actual.height.value_or(-1) != height || actual.bit_depth.value_or(-1) != depth ||
            actual.frame_count.value_or(-1) != frames)
            throw std::runtime_error(api);
    }
};

std::vector<std::uint8_t> decode(std::string_view hex) {
    if (hex.size() % 2 != 0) throw std::runtime_error("invalid hex length");
    std::vector<std::uint8_t> bytes(hex.size() / 2);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        const auto* begin = hex.data() + 2 * i;
        const auto result = std::from_chars(begin, begin + 2, bytes[i], 16);
        if (result.ec != std::errc{} || result.ptr != begin + 2) throw std::runtime_error("invalid hex byte");
    }
    return bytes;
}

class ForwardBuffer : public std::stringbuf {
public:
    using std::stringbuf::stringbuf;
protected:
    pos_type seekoff(off_type, std::ios::seekdir, std::ios::openmode) override { return pos_type(-1); }
    pos_type seekpos(pos_type, std::ios::openmode) override { return pos_type(-1); }
};

void compare(const std::string& row, const std::filesystem::path& path) {
    const auto tab = row.find('\t');
    if (tab == row.npos) throw std::runtime_error("missing input field");
    const auto bytes = decode(std::string_view(row).substr(0, tab));
    Expected expected{};
    std::istringstream fields(row.substr(tab + 1));
    if (!(fields >> expected.detected >> expected.format >> expected.width >> expected.height
          >> expected.depth >> expected.frames)) throw std::runtime_error("invalid reference fields");

    expected.check(detect_format(bytes), "detect_format(span)");
    expected.check(probe(bytes), "probe(span)");

    const std::string data(bytes.begin(), bytes.end());
    auto seekable = std::make_shared<std::istringstream>(data);
    expected.check(detect_format(*seekable), "detect_format(seekable)");
    expected.check(probe(*seekable), "probe(seekable)");
    expected.check(detect_format_async(seekable).get(), "detect_format_async(seekable)");
    expected.check(probe_async(seekable).get(), "probe_async(seekable)");

    ForwardBuffer buffer(data);
    auto forward = std::make_shared<std::istream>(&buffer);
    expected.check(detect_format(*forward), "detect_format(forward)");
    buffer.str(data);
    expected.check(probe(*forward), "probe(forward)");
    buffer.str(data);
    expected.check(detect_format_async(forward).get(), "detect_format_async(forward)");
    buffer.str(data);
    expected.check(probe_async(forward).get(), "probe_async(forward)");

    {
        std::ofstream file(path, std::ios::binary);
        file.exceptions(std::ios::failbit | std::ios::badbit);
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        file.close();
    }
    expected.check(detect_format_file(path), "detect_format_file");
    expected.check(probe_file(path), "probe_file");
    expected.check(detect_format_file_async(path).get(), "detect_format_file_async");
    expected.check(probe_file_async(path).get(), "probe_file_async");
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    std::ifstream cases(argv[1]);
    std::size_t count = 0;
    try {
        std::string row;
        while (std::getline(cases, row)) {
            ++count;
            compare(row, argv[2]);
        }
        if (!cases.eof() || cases.bad() || count != 7133) throw std::runtime_error("incomplete reference corpus");
    } catch (const std::exception& error) {
        std::cerr << "Case " << count << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << count << " cases matched the C# reference\n";
}
