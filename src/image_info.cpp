#include <aspose/imaging/image_info.hpp>
#include "dicom.hpp"
#include "documents.hpp"
#include "header_values.hpp"
#include "heif.hpp"

#include <cstdlib>

namespace aspose::imaging {
namespace {
using detail::chunk_type;
using detail::positive;
using detail::be16;
using detail::be32;
using detail::le16;
using detail::le32;
using Bytes = std::span<const std::uint8_t>;

void read_jpeg(Bytes data, ImageInfo& info) noexcept {
    std::size_t pos = 2; // Skip the start-of-image marker.
    while (pos < data.size()) {
        while (pos < data.size() && data[pos] != 0xff) ++pos;
        while (pos < data.size() && data[pos] == 0xff) ++pos;
        if (pos == data.size()) return;

        const auto marker = data[pos++];
        if (marker == 0x01 || (marker >= 0xd0 && marker <= 0xd9)) continue;
        if (data.size() - pos < 2) return;
        const auto length = be16(data, pos); // Includes the length field itself.
        if (length < 2 || marker == 0xda) return;

        const bool start_of_frame = marker >= 0xc0 && marker <= 0xcf &&
                                    marker != 0xc4 && marker != 0xc8 && marker != 0xcc;
        if (start_of_frame) {
            if (data.size() - pos < 7) return;
            info.bit_depth = positive(data[pos + 2]);
            info.height = positive(be16(data, pos + 3)); // Zero indicates deferred height.
            info.width = positive(be16(data, pos + 5));
            info.frame_count = 1;
            return;
        }

        if (length > data.size() - pos) return;
        pos += length;
    }
}

void read_png(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 25 || be32(data, 8) != 13 || chunk_type(data, 12) != "IHDR") return;
    info.width = positive(be32(data, 16));
    info.height = positive(be32(data, 20));
    info.bit_depth = positive(data[24]);

    if (data.size() < 33) return;
    auto chunks = data.subspan(33); // First chunk after IHDR and its CRC.
    while (chunks.size() >= 8) {
        const auto type = chunk_type(chunks, 4);
        if (type == "IDAT") {
            info.frame_count = 1;
            return;
        }
        const auto length = be32(chunks, 0);
        if (type == "IEND" || chunks.size() < 12 || length > chunks.size() - 12) return;
        if (type == "acTL") {
            if (length == 8) info.frame_count = positive(be32(chunks, 8));
            return;
        }
        chunks = chunks.subspan(std::size_t{12} + length);
    }
}

std::size_t gif_palette_size(std::uint8_t flags) noexcept {
    return (flags & 0x80) == 0 ? 0 : (6u << (flags & 7));
}

// Each sub-block has a one-byte length. Zero terminates the series.
bool skip_gif_subblocks(Bytes& blocks) noexcept {
    while (!blocks.empty()) {
        const auto length = blocks.front();
        blocks = blocks.subspan(1);
        if (length == 0) return true;
        if (length > blocks.size()) return false;
        blocks = blocks.subspan(length);
    }
    return false;
}

void read_gif(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 13) return;
    info.width = positive(le16(data, 6));
    info.height = positive(le16(data, 8));
    const auto start = 13 + gif_palette_size(data[10]);
    if (start > data.size()) return;
    auto blocks = data.subspan(start);
    std::int64_t frames = 0;
    while (!blocks.empty()) {
        std::size_t skip;
        if (blocks.front() == 0x21) {
            skip = 2; // Extension introducer and label.
        } else if (blocks.front() == 0x2c && blocks.size() >= 10) {
            ++frames; // A complete descriptor counts even if the image data is truncated.
            skip = 10 + gif_palette_size(blocks[9]) + 1; // Include the LZW code size.
        } else {
            break;
        }
        if (skip > blocks.size()) break;
        blocks = blocks.subspan(skip);
        if (!skip_gif_subblocks(blocks)) break;
    }
    info.frame_count = positive(frames);
}

std::optional<std::int32_t> webp_frames(Bytes data) noexcept {
    const auto riff_end = std::uint64_t{8} + le32(data, 4);
    const std::uint64_t vp8x_size = le32(data, 16);
    const auto start = 20 + vp8x_size + vp8x_size % 2;
    if (vp8x_size < 10 || start > riff_end || riff_end > data.size()) return std::nullopt;

    auto chunks = data.subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(riff_end - start));
    bool has_animation_header = false;
    std::int32_t frames = 0;
    while (!chunks.empty()) {
        if (chunks.size() < 8) return std::nullopt;
        const auto type = chunk_type(chunks, 0);
        const std::uint64_t size = le32(chunks, 4);
        const auto advance = 8 + size + size % 2;
        if (advance > chunks.size()) return std::nullopt;
        if (type == "ANIM") {
            if (has_animation_header || size != 6) return std::nullopt;
            has_animation_header = true;
        } else if (type == "ANMF") {
            if (!has_animation_header || size < 24) return std::nullopt;
            ++frames;
        }
        chunks = chunks.subspan(static_cast<std::size_t>(advance));
    }
    return positive(frames);
}

std::int32_t le24(Bytes data, std::size_t pos) noexcept {
    return le16(data, pos) | (std::int32_t{data[pos + 2]} << 16);
}

void read_webp(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 16) return;
    const auto type = chunk_type(data, 12);
    if (type == "VP8 ") {
        if (data.size() < 30 || data[23] != 0x9d || data[24] != 1 || data[25] != 0x2a) return;
        info.width = positive(le16(data, 26) & 0x3fff);
        info.height = positive(le16(data, 28) & 0x3fff);
    } else if (type == "VP8L") {
        if (data.size() < 25 || data[20] != 0x2f) return;
        const auto packed = le32(data, 21);
        info.width = 1 + (packed & 0x3fff);
        info.height = 1 + ((packed >> 14) & 0x3fff);
    } else if (type == "VP8X") {
        if (data.size() < 30) return;
        info.width = 1 + le24(data, 24);
        info.height = 1 + le24(data, 27);
        if ((data[20] & 2) != 0) {
            info.frame_count = webp_frames(data);
            return;
        }
    } else {
        return;
    }
    info.frame_count = 1;
}

void read_bmp(Bytes data, ImageInfo& info) noexcept {
    // Detection guarantees the complete DIB size field.
    if (le32(data, 14) == 12) {
        if (data.size() < 26) return;
        info.width = positive(le16(data, 18));
        info.height = positive(le16(data, 20));
        info.bit_depth = positive(le16(data, 24));
    } else {
        if (data.size() < 30) return;
        info.width = positive(static_cast<std::int32_t>(le32(data, 18)));
        const std::int64_t height = static_cast<std::int32_t>(le32(data, 22));
        info.height = positive(std::abs(height));
        info.bit_depth = positive(le16(data, 28));
    }
    info.frame_count = 1;
}

void read_ico(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 14) return;
    const auto count = le16(data, 4);
    if (count == 0) return;
    info.width = data[6] == 0 ? 256 : data[6];
    info.height = data[7] == 0 ? 256 : data[7];
    info.bit_depth = positive(le16(data, 12));
    info.frame_count = count;
}

void read_psd(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 24) return;
    info.height = positive(be32(data, 14));
    info.width = positive(be32(data, 18));
    info.bit_depth = positive(be16(data, 22));
    info.frame_count = 1;
}

void read_emf(Bytes data, ImageInfo& info) noexcept {
    // Detection requires 44 bytes. Widen before subtracting signed bounds.
    const auto coord = [&](std::size_t pos) -> std::int64_t {
        return static_cast<std::int32_t>(le32(data, pos));
    };
    info.width = positive(coord(16) - coord(8) + 1);
    info.height = positive(coord(20) - coord(12) + 1);
    info.frame_count = 1;
}

void read_wmf(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 16 || le32(data, 0) != 0xd7cdc69aU) return;
    const auto units_per_inch = le16(data, 14);
    if (units_per_inch == 0) return;
    const auto coord = [&](std::size_t pos) -> std::int32_t {
        return static_cast<std::int16_t>(le16(data, pos));
    };
    info.width = positive(std::abs(coord(10) - coord(6)) * 96 / units_per_inch);
    info.height = positive(std::abs(coord(12) - coord(8)) * 96 / units_per_inch);
    info.frame_count = 1;
}
} // namespace

ImageInfo probe(std::span<const std::uint8_t> data) noexcept {
    ImageInfo info{detect_format(data)};
    switch (info.format) {
    case ImageFormat::Jpeg: read_jpeg(data, info); break;
    case ImageFormat::Png: read_png(data, info); break;
    case ImageFormat::Gif: read_gif(data, info); break;
    case ImageFormat::WebP: read_webp(data, info); break;
    case ImageFormat::Tiff: detail::read_tiff(data, info); break;
    case ImageFormat::Avif:
    case ImageFormat::Heic: detail::read_heif(data, info); break;
    case ImageFormat::Dicom: detail::read_dicom(data, info); break;
    case ImageFormat::DjVu: detail::read_djvu(data, info); break;
    case ImageFormat::Bmp: read_bmp(data, info); break;
    case ImageFormat::Ico: read_ico(data, info); break;
    case ImageFormat::Psd: read_psd(data, info); break;
    case ImageFormat::Emf: read_emf(data, info); break;
    case ImageFormat::Wmf: read_wmf(data, info); break;
    default: break;
    }
    return info;
}
} // namespace aspose::imaging
