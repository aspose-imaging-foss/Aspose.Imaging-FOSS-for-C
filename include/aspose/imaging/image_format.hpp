#pragma once

#include <cstdint>
#include <span>

namespace aspose::imaging {

enum class ImageFormat {
    Unknown, Png, Jpeg, Gif, Bmp, WebP, Ico, Tiff, Psd, Emf, Wmf, Dicom, DjVu, Avif, Heic
};

// Examines up to 132 bytes. Returns Unknown for incomplete or unrecognized signatures.
[[nodiscard]] ImageFormat detect_format(std::span<const std::uint8_t> data) noexcept;

} // namespace aspose::imaging
