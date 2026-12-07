#include <aspose/imaging/image_format.hpp>

#include <algorithm>
#include <array>
#include <string_view>

namespace aspose::imaging {
namespace {
using namespace std::string_view_literals;

ImageFormat file_type(std::string_view header, std::span<const std::uint8_t> bytes) noexcept {
    if (header.size() < 12 || header.substr(4, 4) != "ftyp") {
        return ImageFormat::Unknown;
    }
    auto major = header.substr(8, 4);
    constexpr std::array heic_brands{"heic"sv, "heix"sv, "hevc"sv, "hevx"sv,
                                     "heim"sv, "heis"sv, "hevm"sv, "hevs"sv};
    if (std::find(heic_brands.begin(), heic_brands.end(), major) != heic_brands.end()) {
        return ImageFormat::Heic;
    }
    if (major == "avif" || major == "avis") {
        return ImageFormat::Avif;
    }
    const auto size = (std::uint32_t{bytes[0]} << 24) | (std::uint32_t{bytes[1]} << 16) |
                      (std::uint32_t{bytes[2]} << 8) | bytes[3];
    const auto end = size == 0 ? header.size() : std::min<std::size_t>(size, header.size());
    for (std::size_t offset = 16; offset + 4 <= end; offset += 4) {
        auto brand = header.substr(offset, 4);
        if (brand == "avif" || brand == "avis") {
            return ImageFormat::Avif;
        }
    }
    return major == "mif1" || major == "mif2" ? ImageFormat::Heic : ImageFormat::Unknown;
}
} // namespace

ImageFormat detect_format(std::span<const std::uint8_t> data) noexcept {
    using namespace std::string_view_literals;
    if (data.empty()) {
        return ImageFormat::Unknown;
    }
    data = data.first(std::min<std::size_t>(132, data.size()));
    const std::string_view header{reinterpret_cast<const char*>(data.data()), data.size()};

    // Preserve C# handler priority when several signatures occur in the same header.
    if (header.starts_with("\x89PNG\r\n\x1a\n"sv)) return ImageFormat::Png;
    if (header.starts_with("\xff\xd8\xff"sv)) return ImageFormat::Jpeg;
    if (header.starts_with("GIF87a") || header.starts_with("GIF89a")) return ImageFormat::Gif;
    if (header.size() >= 18 && header.starts_with("BM") && header.substr(15, 3) == "\0\0\0"sv) {
        const auto size = data[14];
        if (size == 12 || (size >= 16 && size <= 64) || size == 108 || size == 124) {
            return ImageFormat::Bmp;
        }
    }
    if (header.size() >= 12 && header.starts_with("RIFF") && header.substr(8, 4) == "WEBP") {
        return ImageFormat::WebP;
    }
    if (header.starts_with("\0\0\x01\0"sv)) return ImageFormat::Ico;
    if (header.starts_with("II*\0"sv) || header.starts_with("MM\0*"sv)) return ImageFormat::Tiff;
    if (header.starts_with("8BPS")) return ImageFormat::Psd;
    if (header.size() >= 44 && header.starts_with("\x01\0\0\0"sv) && header.substr(40, 4) == " EMF") {
        return ImageFormat::Emf;
    }
    if (header.size() >= 6) {
        const bool standard_wmf = (data[0] == 1 || data[0] == 2) && header.substr(1, 4) == "\0\x09\0\0"sv &&
                                  (data[5] == 1 || data[5] == 3);
        if (standard_wmf || header.starts_with("\x9a\xc6\xcd\xd7"sv)) return ImageFormat::Wmf;
    }
    if (header.size() == 132 && header.substr(128) == "DICM") return ImageFormat::Dicom;
    if (header.starts_with("AT&TFORM")) return ImageFormat::DjVu;
    return file_type(header, data);
}

} // namespace aspose::imaging
