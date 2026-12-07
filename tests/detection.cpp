#include <aspose/imaging/image_format.hpp>

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

namespace {
using aspose::imaging::ImageFormat;
using namespace std::string_view_literals;
using enum ImageFormat;

void expect(std::string_view data, ImageFormat expected, std::string_view label) {
    auto bytes = std::span{reinterpret_cast<const std::uint8_t*>(data.data()), data.size()};
    if (aspose::imaging::detect_format(bytes) != expected) {
        std::cerr << label << " failed at length " << data.size() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void signature(std::string_view data, ImageFormat expected, std::string_view label) {
    for (std::size_t n = 0; n < data.size(); ++n) {
        expect(data.substr(0, n), Unknown, label);
    }
    expect(data, expected, label);
}

void signatures() {
    signature("\x89PNG\r\n\x1a\n"sv, Png, "PNG");
    signature("\xff\xd8\xff"sv, Jpeg, "JPEG");
    signature("GIF87a", Gif, "GIF87a");
    signature("GIF89a", Gif, "GIF89a");
    std::string bmp(18, '\0');
    bmp.replace(0, 2, "BM");
    bmp[14] = 40;
    signature(bmp, Bmp, "BMP");
    for (unsigned n = 0; n <= 255; ++n) {
        bmp[14] = static_cast<char>(n);
        bool valid = n == 12 || (n >= 16 && n <= 64) || n == 108 || n == 124;
        expect(bmp, valid ? Bmp : Unknown, "DIB size");
    }
    bmp[14] = 40;
    bmp[16] = 1;
    expect(bmp, Unknown, "DIB high bytes");
    signature("RIFF1234WEBP", WebP, "WebP");
    expect("RIFF1234WAVE", Unknown, "RIFF audio");
    signature("\0\0\x01\0"sv, Ico, "ICO");
    signature("II*\0"sv, Tiff, "little-endian TIFF");
    signature("MM\0*"sv, Tiff, "big-endian TIFF");
    signature("8BPS", Psd, "PSD");
    std::string emf(40, '\0');
    emf[0] = 1;
    signature(emf + " EMF", Emf, "EMF");
    signature("\x9a\xc6\xcd\xd7\0\0"sv, Wmf, "placeable WMF");
    signature("\x02\0\x09\0\0\x03"sv, Wmf, "standard WMF");
    expect("\x01\0\x09\0\0\x02"sv, Unknown, "invalid WMF version");
    signature(std::string(128, '\0') + "DICM", Dicom, "DICOM");
    signature("AT&TFORM", DjVu, "DjVu");
    signature("\0\0\0\x10" "ftypavif"sv, Avif, "AVIF");
    signature("\0\0\0\x10" "ftypheic"sv, Heic, "HEIC");
}

void file_types() {
    std::string box(4, '\0');
    box += "ftypmif1";
    box.resize(16);
    box += "avis";
    expect(box, Avif, "compatible AVIF");
    box[3] = 19;
    expect(box, Heic, "compatible brand crosses box end");
    box[3] = 20;
    for (auto major : {"heic", "heix", "hevc", "hevx", "heim", "heis", "hevm", "hevs"}) {
        box.replace(8, 4, major);
        expect(box, Heic, "HEIC major brand takes priority");
    }
    box.replace(8, 4, "isom");
    box[3] = 0;
    box.resize(16);
    box.resize(128);
    expect(box + "avif", Avif, "last visible compatible brand");
    box += "free";
    expect(box + "avif", Unknown, "brand beyond signature window");

    std::string overlap(128, '\0');
    overlap += "DICM";
    overlap.replace(0, 8, "AT&TFORM");
    expect(overlap, Dicom, "DICOM before DjVu");
    overlap.replace(0, 6, "GIF89a");
    expect(overlap, Gif, "GIF before DICOM");
}
} // namespace

int main() {
    signatures();
    file_types();
}
