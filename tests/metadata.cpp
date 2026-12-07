#include <aspose/imaging/image_info.hpp>

#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using aspose::imaging::ImageInfo;
using enum aspose::imaging::ImageFormat;
using std::nullopt;
using Bytes = std::span<const std::uint8_t>;

void expect(Bytes bytes, ImageInfo expected, std::string_view label) {
    const auto result = aspose::imaging::probe(bytes);
    if (result.format != expected.format || result.width != expected.width ||
        result.height != expected.height || result.bit_depth != expected.bit_depth ||
        result.frame_count != expected.frame_count) {
        std::cerr << label << " failed at length " << bytes.size() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void jpeg_markers() {
    const ImageInfo expected{Jpeg, 0x456, 0x123, 12, 1};
    for (auto code : {0xc0, 0xc1, 0xc2, 0xc3, 0xc5, 0xc6, 0xc7, 0xc9, 0xca, 0xcb, 0xcd, 0xce, 0xcf}) {
        std::array<std::uint8_t, 11> header{0xff, 0xd8, 0xff, static_cast<std::uint8_t>(code),
                                           0, 11, 12, 1, 0x23, 4, 0x56};
        expect(header, expected, "JPEG frame header");
        expect(Bytes(header).first(10), {Jpeg}, "truncated SOF width");
        header[7] = header[8] = 0;
        expect(header, {Jpeg, 0x456, nullopt, 12, 1}, "deferred JPEG height");
    }

    // APP1 contains a false SOF. The actual progressive frame follows padding,
    // a restart marker and three length-bearing markers in the SOF code range.
    std::vector<std::uint8_t> data{0xff, 0xd8, 0xff, 0xe1, 0, 202, 0xff, 0xc0, 0, 7, 1, 0, 1, 0, 1};
    data.resize(206);
    data.insert(data.end(), {0, 0xff, 0xff, 0xd0, 0xff, 0x01});
    for (auto code : {0xc4, 0xc8, 0xcc}) {
        data.insert(data.end(), {0xff, static_cast<std::uint8_t>(code), 0, 4, 0xff, 0xc0});
    }
    data.insert(data.end(), {0xff, 0xc2, 0, 7, 12, 1, 0x23, 4, 0x56});
    expect(data, expected, "skip JPEG segment payloads");

    data[3] = 0xda;
    expect(data, {Jpeg}, "stop at start of scan");
    data[3] = 0xe1;
    data[5] = 1;
    expect(data, {Jpeg}, "invalid segment length");
    data[4] = 0xff;
    expect(data, {Jpeg}, "segment exceeds input");
}

void png_chunks() {
    std::vector<std::uint8_t> ihdr{0x89, 'P', 'N', 'G', 13, 10, 26, 10,
        0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0, 12, 0, 0, 0, 7, 8};
    const ImageInfo dimensions{Png, 12, 7, 8, nullopt};
    expect(Bytes(ihdr).first(24), {Png}, "truncated IHDR");
    expect(ihdr, dimensions, "readable IHDR fields");
    auto invalid = ihdr;
    invalid[11] = 12;
    expect(invalid, {Png}, "invalid IHDR length");
    invalid = ihdr;
    invalid[12] = 'i';
    expect(invalid, {Png}, "missing initial IHDR");
    invalid = ihdr;
    invalid[16] = 0x80;
    invalid[24] = 0;
    expect(invalid, {Png, nullopt, 7, nullopt, nullopt}, "independent IHDR fields");

    ihdr.resize(33);
    auto data = ihdr;
    data.insert(data.end(), {0, 0, 0, 4, 't', 'E', 'X', 't', 'I', 'D', 'A', 'T', 0, 0, 0, 0});
    const auto control = data.size();
    data.insert(data.end(), {0, 0, 0, 8, 'a', 'c', 'T', 'L', 0, 0, 0, 3, 0, 0, 0, 9, 0, 0, 0, 0});
    expect(data, {Png, 12, 7, 8, 3}, "APNG frames independent of play count");
    expect(Bytes(data).first(data.size() - 1), dimensions, "missing acTL CRC byte");
    data[control + 11] = 0;
    expect(data, dimensions, "zero APNG frame count");
    data[control + 11] = 3;
    data[control + 8] = 0x80;
    expect(data, dimensions, "out-of-range frame count");
    data[control + 3] = 7;
    data[control + 8] = 0;
    expect(data, dimensions, "invalid acTL length");

    data = ihdr;
    data.insert(data.end(), {0xff, 0xff, 0xff, 0xff, 'I', 'D', 'A', 'T'});
    data.insert(data.end(), {0, 0, 0, 8, 'a', 'c', 'T', 'L', 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0});
    expect(data, {Png, 12, 7, 8, 1}, "first IDAT precedes acTL");
    data[37] = 't';
    expect(data, dimensions, "oversized ancillary chunk");
    data = ihdr;
    data.insert(data.end(), {0, 0, 0, 0, 'I', 'E', 'N', 'D', 0, 0, 0, 0});
    data.insert(data.end(), {0, 0, 0, 0, 'I', 'D', 'A', 'T'});
    expect(data, dimensions, "IEND before frame count");
}

void gif_blocks() {
    std::vector<std::uint8_t> data{'G', 'I', 'F', '8', '9', 'a', 40, 0, 20, 0, 0x81, 0, 0};
    data.reserve(320);
    const ImageInfo screen{Gif, 40, 20};
    expect(Bytes(data).first(12), {Gif}, "partial GIF logical screen");
    expect(data, screen, "dimensions before global palette");
    data.insert(data.end(), 12, 0x2c); // Global palette with apparent image markers.
    data.insert(data.end(), {0x21, 0xfe, 255});
    data.insert(data.end(), 255, 0x2c);
    data.insert(data.end(), {2, 0x3b, 0x21, 0});
    expect(data, screen, "extension sub-blocks");
    const std::array<std::uint8_t, 10> descriptor{0x2c, 0, 0, 0, 0, 3, 0, 2, 0, 0x80};
    data.insert(data.end(), descriptor.begin(), descriptor.end());
    expect(Bytes(data).first(data.size() - 1), screen, "incomplete GIF descriptor");
    const ImageInfo one{Gif, 40, 20, nullopt, 1};
    expect(data, one, "descriptor before missing local palette");
    data.insert(data.end(), 6, 0x2c);
    data.insert(data.end(), {2, 3, 0x21, 0x2c, 0x3b, 0}); // Code size and image sub-blocks.
    for (auto stop : {0x3b, 0x55}) {
        auto stopped = data;
        stopped.push_back(static_cast<std::uint8_t>(stop));
        stopped.insert(stopped.end(), descriptor.begin(), descriptor.end());
        expect(stopped, one, "GIF trailer or unknown block stops traversal");
    }
    data.insert(data.end(), descriptor.begin(), descriptor.end());
    expect(data, {Gif, 40, 20, nullopt, 2}, "two descriptors with truncated final frame");
}

using Buffer = std::vector<std::uint8_t>;

void put_le32(Buffer& data, std::size_t pos, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) {
        data[pos + i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
}

void append_chunk(Buffer& file, std::string_view type, const Buffer& payload) {
    file.insert(file.end(), type.begin(), type.end());
    const auto size_offset = file.size();
    file.resize(size_offset + 4);
    put_le32(file, size_offset, static_cast<std::uint32_t>(payload.size()));
    file.insert(file.end(), payload.begin(), payload.end());
    if (payload.size() % 2 != 0) file.push_back(0);
    put_le32(file, 4, static_cast<std::uint32_t>(file.size() - 8));
}

void webp_headers() {
    const Buffer riff{'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'E', 'B', 'P'};
    auto lossy = riff;
    append_chunk(lossy, "VP8 ", {0, 0, 0, 0x9d, 1, 0x2a, 1, 0xc0, 0x34, 0x82});
    expect(lossy, {WebP, 1, 0x234, nullopt, 1}, "VP8 ignores scale bits");
    expect(Bytes(lossy).first(29), {WebP}, "partial VP8 header");
    lossy[23] = 0;
    expect(lossy, {WebP}, "invalid VP8 start code");

    auto lossless = riff;
    append_chunk(lossless, "VP8L", {0x2f, 0, 0, 0, 0});
    put_le32(lossless, 21, 0xf0000000u | (345u << 14) | 920u);
    expect(Bytes(lossless).first(25), {WebP, 921, 346, nullopt, 1}, "VP8L packed dimensions");
    expect(Bytes(lossless).first(24), {WebP}, "partial VP8L header");
    lossless[20] = 0;
    expect(lossless, {WebP}, "invalid VP8L signature");

    auto extended = riff;
    append_chunk(extended, "VP8X", {0, 0, 0, 0, 0, 0, 1, 255, 255, 255, 0});
    expect(extended, {WebP, 65537, 16777216, nullopt, 1}, "24-bit canvas dimensions");
    extended[20] = 2;
    const ImageInfo canvas{WebP, 65537, 16777216};
    expect(extended, canvas, "animated canvas without frames");
    auto early_frame = extended;
    append_chunk(early_frame, "ANMF", Buffer(24));
    expect(early_frame, canvas, "frame before animation header");
    auto bad_header = extended;
    append_chunk(bad_header, "ANIM", Buffer(5));
    append_chunk(bad_header, "ANMF", Buffer(24));
    expect(bad_header, canvas, "wrong animation header size");

    append_chunk(extended, "ANIM", Buffer(6));
    auto duplicate = extended;
    append_chunk(duplicate, "ANIM", Buffer(6));
    append_chunk(duplicate, "ANMF", Buffer(24));
    expect(duplicate, canvas, "duplicate animation header");
    auto short_frame = extended;
    append_chunk(short_frame, "ANMF", Buffer(23));
    expect(short_frame, canvas, "undersized frame");

    append_chunk(extended, "XMP ", {42});
    append_chunk(extended, "ANMF", Buffer(24));
    append_chunk(extended, "ANMF", Buffer(25));
    const ImageInfo two{WebP, 65537, 16777216, nullopt, 2};
    expect(extended, two, "odd-sized padded chunks and two frames");
    expect(Bytes(extended).first(extended.size() - 1), canvas, "truncated RIFF");
    auto no_pad = extended;
    no_pad.pop_back();
    put_le32(no_pad, 4, static_cast<std::uint32_t>(no_pad.size() - 8));
    expect(no_pad, canvas, "missing frame padding inside RIFF");
    const auto end = extended.size();
    append_chunk(extended, "ANMF", Buffer(24));
    put_le32(extended, 4, static_cast<std::uint32_t>(end - 8));
    expect(extended, two, "ignore bytes beyond RIFF");
    put_le32(extended, 16, 0xffffffffu);
    expect(extended, canvas, "oversized VP8X chunk");
}

void bmp_headers() {
    std::array<std::uint8_t, 30> data{'B', 'M'};
    data[14] = 12;
    data[19] = 1;
    data[20] = 8;
    data[24] = 24;
    expect(Bytes(data).first(25), {Bmp}, "truncated core BMP");
    expect(Bytes(data).first(26), {Bmp, 256, 8, 24, 1}, "OS/2 core BMP");

    data[20] = 0;
    data[22] = 0x10;
    data[23] = data[24] = data[25] = 0xff;
    data[28] = 32;
    for (auto size : {16, 40, 64, 108, 124}) {
        data[14] = static_cast<std::uint8_t>(size);
        expect(Bytes(data).first(29), {Bmp}, "truncated info BMP");
        expect(data, {Bmp, 256, 240, 32, 1}, "top-down BMP");
    }
    data[21] = 0xff;
    data[22] = data[23] = data[24] = 0;
    data[25] = 0x80;
    data[28] = 0;
    expect(data, {Bmp, nullopt, nullopt, nullopt, 1}, "negative width and INT32_MIN height");
}

void icon_and_psd() {
    std::array<std::uint8_t, 14> ico{0, 0, 1, 0, 2, 1, 0, 32, 0, 0, 1, 0, 24, 0};
    expect(Bytes(ico).first(13), {Ico}, "truncated ICO");
    expect(ico, {Ico, 256, 32, 24, 258}, "first ICO entry");
    ico[7] = ico[12] = 0;
    expect(ico, {Ico, 256, 256, nullopt, 258}, "ICO unspecified bit count");
    ico[4] = ico[5] = 0;
    expect(ico, {Ico}, "empty ICO directory");

    std::array<std::uint8_t, 24> psd{'8', 'B', 'P', 'S'};
    psd[16] = 2;
    psd[20] = 1;
    psd[23] = 16;
    expect(Bytes(psd).first(23), {Psd}, "truncated PSD");
    expect(psd, {Psd, 256, 512, 16, 1}, "big-endian PSD");
    psd[18] = 0x80;
    psd[23] = 0;
    expect(psd, {Psd, nullopt, 512, nullopt, 1}, "PSD fields outside their ranges");
}

void metafiles() {
    std::array<std::uint8_t, 44> emf{1};
    emf[40] = ' ';
    emf[41] = 'E';
    emf[42] = 'M';
    emf[43] = 'F';
    expect(Bytes(emf).first(43), {Unknown}, "truncated EMF signature");
    expect(emf, {Emf, 1, 1, nullopt, 1}, "inclusive EMF bounds");
    emf[11] = 0x80;
    emf[16] = emf[17] = emf[18] = 0xff;
    emf[19] = 0x7f;
    expect(emf, {Emf, nullopt, 1, nullopt, 1}, "wide signed EMF bounds");

    std::array<std::uint8_t, 16> wmf{0x9a, 0xc6, 0xcd, 0xd7, 0, 0, 100, 0, 0, 0, 0x36, 0xff, 14, 0, 0xa0, 5};
    expect(Bytes(wmf).first(15), {Wmf}, "truncated placeable WMF");
    expect(wmf, {Wmf, 20, nullopt, nullopt, 1}, "flipped and fractional WMF extents");
    wmf[14] = wmf[15] = 0;
    expect(wmf, {Wmf}, "WMF without units per inch");
    wmf = {1, 0, 9, 0, 0, 3};
    expect(wmf, {Wmf}, "standard WMF");
}
} // namespace

int main() {
    jpeg_markers();
    png_chunks();
    gif_blocks();
    webp_headers();
    bmp_headers();
    icon_and_psd();
    metafiles();
    expect({}, {Unknown}, "empty input");
    expect(std::array<std::uint8_t, 6>{'G', 'I', 'F', '8', '9', 'a'}, {Gif}, "GIF signature alone");
}
