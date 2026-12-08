#include "probe.hpp"
#include "input.hpp"

#include <array>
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

bool rewind_if_seekable(std::streambuf& buf, const std::stop_token& stop) {
    detail::check_stop(stop);
    if (buf.pubseekoff(0, std::ios::cur, input_mode) == std::streampos(-1)) return false;
    detail::check_stop(stop);
    if (buf.pubseekoff(0, std::ios::beg, input_mode) != std::streampos(0))
        throw std::ios_base::failure("Could not rewind image input");
    return true;
}

// Use the stream buffer directly so a short transfer does not set failbit or hide an I/O exception.
std::size_t read_fully(std::streambuf& buf, std::span<std::uint8_t> dst, const std::stop_token& stop) {
    std::size_t done = 0;
    while (done < dst.size()) {
        detail::check_stop(stop);
        const auto wanted = static_cast<std::streamsize>(dst.size() - done);
        const auto n = buf.sgetn(reinterpret_cast<char*>(dst.data() + done), wanted);
        detail::check_stop(stop);
        if (n < 0 || n > wanted) throw std::ios_base::failure("Invalid image input read count");
        if (n == 0) {
            const auto c = buf.sbumpc();
            detail::check_stop(stop);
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
    SeekableInput(std::streambuf& buf, const Header& header, std::uint64_t position,
                  const std::stop_token& stop)
        : buf_(buf), header_(header), position_(position), stop_(stop) {}

    void read_at(std::uint64_t offset, std::span<std::uint8_t> output) override {
        detail::check_stop(stop_);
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
        if (read_fully(buf_, output, stop_) != output.size())
            throw std::ios_base::failure("Image input ended before its reported size");
        position_ = offset + output.size();
    }

private:
    std::streambuf& buf_;
    const Header& header_;
    std::uint64_t position_;
    const std::stop_token& stop_;
};

// A buffered forward-only stream can still be cancelled during a long metadata walk.
class BufferedInput final : public detail::RandomAccessInput {
public:
    BufferedInput(std::span<const std::uint8_t> data, const std::stop_token& stop)
        : data_(data), stop_(stop) {}

    void read_at(std::uint64_t offset, std::span<std::uint8_t> output) override {
        detail::check_stop(stop_);
        std::copy_n(data_.data() + offset, output.size(), output.begin());
    }

private:
    std::span<const std::uint8_t> data_;
    const std::stop_token& stop_;
};
} // namespace

std::ifstream detail::open_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::ios_base::failure("Could not open image input file");
    return file;
}

ImageFormat detail::detect_stream(std::istream& stream, const std::stop_token& stop) {
    check_stop(stop);
    auto& buf = buffer(stream);
    rewind_if_seekable(buf, stop);
    Header header;
    const auto n = read_fully(buf, header, stop);
    return detect_format(std::span(header).first(n));
}

ImageInfo detail::probe_stream(std::istream& stream, const std::stop_token& stop) {
    check_stop(stop);
    auto& buf = buffer(stream);
    const bool seekable = rewind_if_seekable(buf, stop);
    Header header;
    const auto n = read_fully(buf, header, stop);
    if (n < header.size()) return probe(std::span(header).first(n));

    if (!seekable) {
        std::vector<std::uint8_t> data(header.begin(), header.end());
        std::array<std::uint8_t, 8192> chunk;
        std::size_t count;
        do {
            count = read_fully(buf, chunk, stop);
            data.insert(data.end(), chunk.begin(), chunk.begin() + count);
        } while (count == chunk.size());
        if (!stop.stop_possible()) return probe(data);
        BufferedInput input(data, stop);
        return probe_format(Bytes(input, data.size()), detect_format(header));
    }

    const auto format = detect_format(header);
    if (format == ImageFormat::Unknown) return ImageInfo{format};
    check_stop(stop);
    const std::streamoff length = buf.pubseekoff(0, std::ios::end, input_mode);
    if (length < static_cast<std::streamoff>(header.size()))
        throw std::ios_base::failure("Could not determine image input size");
    const auto size = static_cast<std::uint64_t>(length);
    SeekableInput input(buf, header, size, stop);
    return detail::probe_format(detail::Bytes(input, size), format);
}

ImageFormat detect_format(std::istream& stream) {
    return detail::detect_stream(stream, {});
}

ImageInfo probe(std::istream& stream) {
    return detail::probe_stream(stream, {});
}

ImageFormat detect_format_file(const std::filesystem::path& path) {
    auto file = detail::open_file(path);
    return detect_format(file);
}

ImageInfo probe_file(const std::filesystem::path& path) {
    auto file = detail::open_file(path);
    return probe(file);
}

} // namespace aspose::imaging
