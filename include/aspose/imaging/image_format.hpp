#pragma once

#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <span>

namespace aspose::imaging {

enum class ImageFormat {
    Unknown, Png, Jpeg, Gif, Bmp, WebP, Ico, Tiff, Psd, Emf, Wmf, Dicom, DjVu, Avif, Heic
};

// Examines up to 132 bytes. Returns Unknown for incomplete or unrecognized signatures.
[[nodiscard]] ImageFormat detect_format(std::span<const std::uint8_t> data) noexcept;

// Starts at byte zero for seekable streams and at the current byte for forward-only streams.
[[nodiscard]] ImageFormat detect_format(std::istream& stream);
[[nodiscard]] ImageFormat detect_format_file(const std::filesystem::path& path);

} // namespace aspose::imaging
