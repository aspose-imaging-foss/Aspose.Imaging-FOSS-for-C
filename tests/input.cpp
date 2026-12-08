#include <aspose/imaging/async_input.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {
using namespace aspose::imaging;
using namespace std::string_view_literals;
namespace fs = std::filesystem;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

std::string png() {
    std::string s("\x89PNG\r\n\x1a\n\0\0\0\rIHDR"sv);
    s += "\0\0\0\x14\0\0\0\x0f\x08"sv;
    s.resize(33);
    return s;
}

// A forward-only stream can deliver less than requested without reaching EOF.
class ShortReads : public std::stringbuf {
public:
    explicit ShortReads(const std::string& data) : std::stringbuf(data, std::ios::in) {}
protected:
    std::streamsize xsgetn(char* dst, std::streamsize n) override {
        return std::stringbuf::xsgetn(dst, std::min<std::streamsize>(n, 3));
    }
    pos_type seekoff(off_type, std::ios::seekdir, std::ios::openmode) override { return pos_type(-1); }
};

void short_reads() {
    auto data = png();
    data += "\0\0\0\0IDAT"sv;
    data.resize(10000, 'p');
    ShortReads src("skip" + data);
    std::istream stream(&src);
    stream.ignore(4);
    auto info = probe(stream);
    check(info.format == ImageFormat::Png && info.width == 20 && info.height == 15 &&
          info.bit_depth == 8 && info.frame_count == 1, "forward-only probe from current position");
    check(stream.peek() == std::char_traits<char>::eof(), "forward-only probe consumes remainder");

    ShortReads header(data);
    std::istream detector(&header);
    check(detect_format(detector) == ImageFormat::Png && header.in_avail() == 10000 - 132,
          "detection reads exactly one signature on forward-only input");
    std::istringstream seekable(data);
    seekable.seekg(1000);
    check(detect_format(seekable) == ImageFormat::Png && seekable.tellg() == 132, "detection rewinds");
    seekable.seekg(0, std::ios::end);
    seekable.get(); // Leave EOF and failbit set.
    check(probe(seekable).width == 20, "seekable input can be reused after EOF");
}

// The PNG ancillary chunk is almost 4 GiB. Only the prefix and final acTL are readable.
class SparsePng : public std::streambuf {
public:
    std::string prefix = png();
    const std::string tail{"\0\0\0\x08" "acTL\0\0\0\x03\0\0\0\0\0\0\0\0"sv};
    const off_type tail_pos = off_type{0xffffffffu} + 45;
    bool fail_seek = false;
    bool fail_read = false;
    bool premature_eof = false;
    std::size_t bytes_read = 0;

    SparsePng() {
        prefix += "\xff\xff\xff\xff" "iTXt"sv;
        prefix.resize(132);
    }
protected:
    pos_type seekoff(off_type offset, std::ios::seekdir dir, std::ios::openmode) override {
        if (dir == std::ios::end) offset += tail_pos + static_cast<off_type>(tail.size());
        else if (dir == std::ios::cur) offset += pos_;
        if (offset < 0 || (fail_seek && dir == std::ios::beg && offset >= tail_pos)) return pos_type(-1);
        return pos_ = offset;
    }
    std::streamsize xsgetn(char* dst, std::streamsize n) override {
        const bool at_tail = pos_ >= tail_pos;
        if (at_tail && fail_read) throw std::runtime_error("injected read error");
        if (at_tail && premature_eof) return 0;
        const auto& bytes = at_tail ? tail : prefix;
        const auto offset = static_cast<std::size_t>(at_tail ? pos_ - tail_pos : pos_);
        check(offset <= bytes.size(), "read inside skipped payload");
        n = std::min<std::streamsize>({n, 3, static_cast<std::streamsize>(bytes.size() - offset)});
        std::memcpy(dst, bytes.data() + offset, static_cast<std::size_t>(n));
        bytes_read += static_cast<std::size_t>(n);
        pos_ += n;
        return n;
    }
private:
    off_type pos_ = 17;
};

template<class F>
void expect_io_failure(F run, const char* message) {
    try { run(); } catch (const std::ios_base::failure&) { return; }
    throw std::runtime_error(message);
}

void sparse_and_errors() {
    SparsePng input;
    std::istream stream(&input);
    auto info = probe(stream);
    check(info.frame_count == 3 && info.width == 20 && input.bytes_read < 160, "seek over large chunk");
    input.bytes_read = 0;
    auto async_stream = std::make_shared<std::istream>(&input);
    auto async_info = probe_async(async_stream).get();
    check(async_info.frame_count == 3 && async_info.width == 20 && input.bytes_read < 160,
          "async seek over large chunk");
    input.fail_seek = true;
    expect_io_failure([&] { (void)probe(stream); }, "seek failure missing");
    input.fail_seek = false;
    input.fail_read = true;
    bool propagated = false;
    try { (void)probe(stream); }
    catch (const std::runtime_error& e) { propagated = e.what() == "injected read error"sv; }
    check(propagated, "original read error missing");
    input.fail_read = false;
    input.premature_eof = true;
    expect_io_failure([&] { (void)probe(stream); }, "unexpected EOF missing");
    stream.setstate(std::ios::badbit);
    expect_io_failure([&] { (void)detect_format(stream); }, "bad stream accepted");
}

void files() {
    const auto dir = fs::temp_directory_path() / ("aspose-imaging-io-" + std::to_string(std::random_device{}()));
    check(fs::create_directory(dir), "could not create test directory");
    struct Cleanup {
        fs::path dir;
        ~Cleanup() { std::error_code ignored; fs::remove_all(dir, ignored); }
    } cleanup{dir};
    const auto path = dir / "image header.bin";
    expect_io_failure([&] { (void)probe_file(path); }, "missing file accepted");
    expect_io_failure([&] { (void)probe_file_async(path).get(); }, "missing async file accepted");
    {
        std::ofstream out(path, std::ios::binary);
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out << png();
    }
    const auto info = probe_file(path);
    const auto async_info = probe_file_async(path).get();
    check(detect_format_file_async(path).get() == info.format && async_info.format == info.format &&
          async_info.width == info.width && async_info.height == info.height &&
          async_info.bit_depth == info.bit_depth && async_info.frame_count == info.frame_count,
          "asynchronous file metadata");
    check(detect_format_file(path) == ImageFormat::Png && info.format == ImageFormat::Png &&
          info.width == 20 && info.height == 15 && info.bit_depth == 8 && !info.frame_count,
          "probing a truncated image by path");
}
} // namespace

int main() {
    short_reads();
    sparse_and_errors();
    files();
}
