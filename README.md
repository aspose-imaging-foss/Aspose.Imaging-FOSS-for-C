# Aspose.Imaging FOSS for C++

A staged C++20 port of the [C# image header library at revision 0f8899ff](https://github.com/aspose-imaging-foss/Aspose.Imaging.Foss/tree/0f8899ff8372f6fd5b0d374a1c6b532b7c4cf92f). Stage 1 provides in-memory format detection for PNG (including APNG), JPEG, GIF, BMP, WebP, ICO, TIFF, PSD, EMF, WMF, DICOM, DjVu, AVIF and HEIC.

## Usage

Link the CMake target `aspose::imaging` after including this project with `add_subdirectory`. The detector accepts a borrowed byte span, examines at most 132 bytes and performs no heap allocation. An incomplete or unrecognized signature returns `ImageFormat::Unknown`.

```cpp
#include <aspose/imaging/image_format.hpp>
#include <array>
#include <cassert>

int main() {
    const std::array<std::uint8_t, 6> header{'G', 'I', 'F', '8', '9', 'a'};
    assert(aspose::imaging::detect_format(header) == aspose::imaging::ImageFormat::Gif);
}
```

Build and test with CMake 3.20 or later and a C++20 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Porting milestones

| Stage | Deliverable | Acceptance check |
| --- | --- | --- |
| 1 (complete) | CMake library and byte-span format detector | Match the C# detector on all 14 formats, short signatures, overlapping signatures and ISO brand boundaries. |
| 2 | Optional metadata fields and fixed-layout formats | Verify BMP, ICO, PSD, EMF and WMF dimensions, depth, counts and missing fields. |
| 3 | JPEG and PNG/APNG metadata | Verify marker and chunk traversal, deferred JPEG height and APNG frame counts. |
| 4 | GIF and WebP metadata | Verify palettes, sub-blocks, RIFF padding and frame counts on truncated animations. |
| 5 | TIFF and DjVu documents | Verify both TIFF byte orders, directory cycles, bundled documents and page counts. |
| 6 | DICOM metadata | Verify transfer syntaxes, pixel dimensions and stopping before pixel data. |
| 7 | AVIF and HEIC metadata | Verify primary item associations, fallback dimensions and 64-bit box sizes. |
| 8 | File paths and synchronous streams | Verify short reads, I/O errors and seeking past large payloads. |
| 9 | Asynchronous I/O and cancellation | Verify cancellation before and during reads, reader lifetime and parity with synchronous results. |
| 10 | Packaging and release verification | Test GCC, Clang and MSVC, then consume the installed CMake package and compare public API results with C#. |
