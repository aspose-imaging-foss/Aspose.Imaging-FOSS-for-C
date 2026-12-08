#include "probe.hpp"

#include <array>
#include <fstream>
#include <vector>

namespace aspose::imaging {
namespace {
using Header = std::array<std::uint8_t, detail::signature_size>;
constexpr auto input_mode = std::ios::in;

std::streambuf& buffer(std::istream& stream) {
    if (!stream.rdbuf() || stream.bad() || (stream.fail() && !stream.eof()))
        throw std::ios_base::failure("Image input stream is not readable");
    if (stream.eof()) stream.clear();
    return *stream.rdbuf();
}

bool rewind_if_seekable(std::streambuf& buf) {
    if (buf.pubseekoff(0, std::ios::cur, input_mode) == std::streampos(-1)) return false;
    if (buf.pubseekoff(0, std::ios::beg, input_mode) != std::streampos(0))
        throw std::ios_base::failure("Could not rewind image input");
    return true;
}

// Use the stream buffer directly so a short transfer does not set failbit or hide an I/O exception.
std::size_t read_fully(std::streambuf& buf, std::span<std::uint8_t> dst) {
    std::size_t done = 0;
    while (done < dst.size()) {
        const auto wanted = static_cast<std::streamsize>(dst.size() - done);
        const auto n = buf.sgetn(reinterpret_cast<char*>(dst.data() + done), wanted);
        if (n < 0 || n > wanted) throw std::ios_base::failure("Invalid image input read count");
        if (n == 0) {
            const auto c = buf.sbumpc();
            if (std::char_traits<char>::eq_int_type(c, std::char_traits<char>::eof())) break;
            dst[done++] = static_cast<std::uint8_t>(std::char_traits<char>::to_char_type(c));
        } else {
            done += static_cast<std::size_t>(n);
        }
    }
    return done;
}

class SeekableInput final : public detail::RandomAccessInput {
public:
    SeekableInput(std::streambuf& buf, const Header& header, std::uint64_t position)
        : buf_(buf), header_(header), position_(position) {}

    void read_at(std::uint64_t offset, std::span<std::uint8_t> output) override {
        if (offset < header_.size()) {
            const auto pos = static_cast<std::size_t>(offset);
            const auto n = std::min(output.size(), header_.size() - pos);
            std::copy_n(header_.data() + pos, n, output.begin());
            offset += n;
            output = output.subspan(n);
        }
        if (output.empty()) return;
        if (position_ != offset) {
            const auto target = static_cast<std::streamoff>(offset);
            if (buf_.pubseekoff(target, std::ios::beg, input_mode) != std::streampos(target))
                throw std::ios_base::failure("Could not seek to image metadata");
        }
        if (read_fully(buf_, output) != output.size())
            throw std::ios_base::failure("Image input ended before its reported size");
        position_ = offset + output.size();
    }

private:
    std::streambuf& buf_;
    const Header& header_;
    std::uint64_t position_;
};

std::ifstream open_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::ios_base::failure("Could not open image input file");
    return file;
}
} // namespace

ImageFormat detect_format(std::istream& stream) {
    auto& buf = buffer(stream);
    rewind_if_seekable(buf);
    Header header;
    const auto n = read_fully(buf, header);
    return detect_format(std::span(header).first(n));
}

ImageInfo probe(std::istream& stream) {
    auto& buf = buffer(stream);
    const bool seekable = rewind_if_seekable(buf);
    Header header;
    const auto n = read_fully(buf, header);
    if (n < header.size()) return probe(std::span(header).first(n));

    if (!seekable) {
        std::vector<std::uint8_t> data(header.begin(), header.end());
        std::array<std::uint8_t, 8192> chunk;
        std::size_t count;
        do {
            count = read_fully(buf, chunk);
            data.insert(data.end(), chunk.begin(), chunk.begin() + count);
        } while (count == chunk.size());
        return probe(data);
    }

    const auto format = detect_format(header);
    if (format == ImageFormat::Unknown) return ImageInfo{format};
    const std::streamoff length = buf.pubseekoff(0, std::ios::end, input_mode);
    if (length < static_cast<std::streamoff>(header.size()))
        throw std::ios_base::failure("Could not determine image input size");
    const auto size = static_cast<std::uint64_t>(length);
    SeekableInput input(buf, header, size);
    return detail::probe_format(detail::Bytes(input, size), format);
}

ImageFormat detect_format_file(const std::filesystem::path& path) {
    auto file = open_file(path);
    return detect_format(file);
}

ImageInfo probe_file(const std::filesystem::path& path) {
    auto file = open_file(path);
    return probe(file);
}

} // namespace aspose::imaging
