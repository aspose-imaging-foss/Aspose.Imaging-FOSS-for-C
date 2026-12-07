#include <aspose/imaging/image_info.hpp>

#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>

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
    bmp_headers();
    icon_and_psd();
    metafiles();
    expect({}, {Unknown}, "empty input");
    expect(std::array<std::uint8_t, 6>{'G', 'I', 'F', '8', '9', 'a'}, {Gif}, "format-only probe");
}
