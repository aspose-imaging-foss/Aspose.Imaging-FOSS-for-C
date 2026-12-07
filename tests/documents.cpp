#include <aspose/imaging/image_info.hpp>

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using aspose::imaging::ImageInfo;
using enum aspose::imaging::ImageFormat;
using std::nullopt;
using Bytes = std::span<const std::uint8_t>;
using Buffer = std::vector<std::uint8_t>;

void expect(Bytes data, ImageInfo expected, std::string_view label) {
    const auto info = aspose::imaging::probe(data);
    if (info.format != expected.format || info.width != expected.width || info.height != expected.height ||
        info.bit_depth != expected.bit_depth || info.frame_count != expected.frame_count) {
        std::cerr << label << " failed at length " << data.size() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void append_int(Buffer& out, std::uint32_t value, unsigned size, bool big) {
    for (unsigned i = 0; i < size; ++i) {
        const unsigned shift = 8 * (big ? size - 1 - i : i);
        out.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void tiff_fields(bool big) {
    Buffer data = big ? Buffer{'M', 'M', 0, 42} : Buffer{'I', 'I', 42, 0};
    auto number = [&](std::uint32_t n, unsigned size) { append_int(data, n, size, big); };
    auto entry = [&](unsigned tag, unsigned type, std::uint32_t count) {
        number(tag, 2);
        number(type, 2);
        number(count, 4);
    };
    number(8, 4);
    number(3, 2);
    entry(256, 4, 1); number(70000, 4);
    entry(257, 3, 2); number(0x1234, 2); number(99, 2);
    entry(258, 3, 3); number(50, 4);
    number(8, 4); // Self-reference.
    number(16, 2); // Only the first out-of-line sample has to be readable.
    expect(data, {Tiff, 70000, 0x1234, 16, 1}, "inline and external TIFF fields");
    expect(Bytes(data).first(51), {Tiff, 70000, 0x1234, nullopt, 1}, "truncated external value");
    expect(Bytes(data).first(33), {Tiff, 70000, nullopt, nullopt, 1}, "partial first directory");
    data.resize(10);
    entry(256, 4, 1); number(0x80000000, 4);
    entry(257, 2, 1); number(40, 4);
    entry(258, 3, 0); number(8, 4);
    expect(data, {Tiff, nullopt, nullopt, nullopt, 1}, "invalid range, type and count");
}

void tiff_chains() {
    Buffer data{'I', 'I', 42, 0, 8, 0, 0, 0};
    auto directory = [&](std::uint32_t next) {
        append_int(data, 0, 2, false);
        append_int(data, next, 4, false);
    };
    directory(14);
    directory(20);
    directory(26);
    directory(14); // Non-cyclic prefix followed by a three-directory cycle.
    expect(data, {Tiff, nullopt, nullopt, nullopt, 4}, "TIFF cycle after a prefix");
    expect(Bytes(data).first(16), {Tiff, nullopt, nullopt, nullopt, 2}, "readable second IFD count");
    expect(Bytes(data).first(15), {Tiff, nullopt, nullopt, nullopt, 1}, "partial second IFD count");
    data.resize(14);
    append_int(data, 1, 2, false);
    append_int(data, 256, 2, false);
    append_int(data, 4, 2, false);
    append_int(data, 1, 4, false);
    append_int(data, 320, 4, false);
    append_int(data, 0xffffffff, 4, false);
    expect(data, {Tiff, nullopt, nullopt, nullopt, 2}, "later tags and dangling next offset");

    data.resize(8);
    for (unsigned i = 1; i <= 65537; ++i) directory(8 + 6 * i);
    expect(data, {Tiff, nullopt, nullopt, nullopt, 65536}, "TIFF page limit");
    expect(Buffer{'I','I',42,0,1}, {Tiff, nullopt, nullopt, nullopt, 1}, "partial initial offset");
}

void chunk(Buffer& parent, std::string_view id, const Buffer& payload) {
    parent.insert(parent.end(), id.begin(), id.end());
    append_int(parent, static_cast<std::uint32_t>(payload.size()), 4, true);
    parent.insert(parent.end(), payload.begin(), payload.end());
    if (payload.size() % 2) parent.push_back(0);
}

Buffer document(const Buffer& payload) {
    Buffer file{'A', 'T', '&', 'T'};
    chunk(file, "FORM", payload);
    return file;
}

void djvu_pages() {
    Buffer page{'D','J','V','U'};
    chunk(page, "JUNK", {5});
    chunk(page, "INFO", {1, 2, 3, 4});
    const auto single = document(page);
    expect(single, {DjVu, 258, 772, nullopt, 1}, "odd chunk before page INFO");
    expect(Bytes(single).first(single.size() - 1), {DjVu, nullopt, nullopt, nullopt, 1}, "partial INFO");
    expect(Bytes(single).first(15), {DjVu}, "incomplete FORM header");
    Buffer stopped{'D','J','V','U'};
    chunk(stopped, "JUNK", {});
    chunk(stopped, "INFO", {1, 2, 3, 4});
    expect(document(stopped), {DjVu, nullopt, nullopt, nullopt, 1}, "zero-size chunk");

    for (auto flag : {0x81, 0x01}) {
        Buffer bundle{'D','J','V','M'};
        chunk(bundle, "DIRM", {static_cast<std::uint8_t>(flag), 0, 9});
        chunk(bundle, "FORM", {'D','J','V','I'});
        chunk(bundle, "FORM", {'D','J','V','U'});
        chunk(bundle, "FORM", page);
        chunk(bundle, "FORM", {'T','H','U','M'});
        auto file = document(bundle);
        const auto count = flag == 0x81 ? std::optional<std::int32_t>{2} : nullopt;
        expect(file, {DjVu, 258, 772, nullopt, count}, "only inline pages in a complete bundle");
        file.pop_back();
        expect(file, {DjVu, 258, 772}, "preserve dimensions in a truncated document");
    }
}
} // namespace

int main() {
    tiff_fields(false);
    tiff_fields(true);
    tiff_chains();
    djvu_pages();
}
