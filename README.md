# Aspose.Imaging FOSS for C++

A staged C++20 port of the [C# image header library at revision 0f8899ff](https://github.com/aspose-imaging-foss/Aspose.Imaging.Foss/tree/0f8899ff8372f6fd5b0d374a1c6b532b7c4cf92f). The library provides format detection and header probing for PNG (including APNG), JPEG, GIF, BMP, WebP, ICO, TIFF, PSD, EMF, WMF, DICOM, DjVu, AVIF and HEIC.

## Usage

Link the CMake target `aspose::imaging` from the installed package or include the project with `add_subdirectory`. The detector accepts a borrowed byte span, examines at most 132 bytes and performs no heap allocation. An incomplete or unrecognized signature returns `ImageFormat::Unknown`.

```cpp
#include <aspose/imaging/image_format.hpp>
#include <array>
#include <cassert>

int main() {
    const std::array<std::uint8_t, 6> header{'G', 'I', 'F', '8', '9', 'a'};
    assert(aspose::imaging::detect_format(header) == aspose::imaging::ImageFormat::Gif);
}
```

Include `<aspose/imaging/image_info.hpp>` and call `probe(bytes)` to get an `ImageInfo`. Its `width`, `height`, `bit_depth` and `frame_count` fields are independently optional. Missing or out-of-range values use `std::nullopt`. A partial header can still identify the format.

| Format | Available metadata |
| --- | --- |
| JPEG | Dimensions, sample precision and one frame from the first start-of-frame marker. A deferred height is unknown. |
| PNG/APNG | Dimensions and bit depth from IHDR. A complete acTL before the first IDAT supplies the animation frame count. Reaching IDAT first indicates one frame. |
| GIF | Logical screen dimensions and the number of complete image descriptors encountered. A descriptor counts even when its image data is truncated. |
| WebP | Dimensions from VP8, VP8L or VP8X. Static images report one frame. Animated images report a count when the declared RIFF is complete and contains a valid animation header followed by frame chunks. |
| TIFF | Dimensions and bits per sample from the first image directory in either byte order. Distinct directories are counted as pages up to a limit of 65,536. |
| DjVu | Dimensions from a page INFO chunk. Single-page files report one page. Complete bundled documents count embedded DJVU pages and skip dictionaries and thumbnails. The page count is unknown for indirect or truncated multipage documents. |
| DICOM | Rows, Columns and Bits Allocated from preamble-bearing files. The reader supports implicit VR little endian and explicit VR in both byte orders. It stops at Pixel Data, an undefined length or 100,000 data set elements. Frame count is unknown. |
| AVIF and HEIC | Dimensions from the first associated `ispe` property of the primary image. If the association is missing or unusable, the reader uses the largest `ispe` by pixel area. Bit depth and frame count are unknown. |
| BMP | Dimensions, bits per pixel and one frame. Supports OS/2 core headers and top-down bitmaps. |
| ICO | Dimensions and bit depth of the first entry, plus the declared image count. A zero dimension byte denotes 256 pixels. |
| PSD | Dimensions, bits per channel and one frame. |
| EMF | Dimensions from inclusive device bounds and one frame. |
| WMF | Placeable headers with nonzero units per inch give dimensions at 96 DPI and one frame. Standard headers identify the format only. |

### Files and synchronous streams

Use `probe_file(path)` or `detect_format_file(path)` with a `std::filesystem::path`. Both open the file in binary mode. For an existing binary `std::istream`, call `probe(stream)` or `detect_format(stream)`.

```cpp
#include <aspose/imaging/image_info.hpp>
#include <fstream>

auto info = aspose::imaging::probe_file("image.heic");
std::ifstream input("image.dcm", std::ios::binary);
auto format = aspose::imaging::detect_format(input);
```

Seekable streams are read from the beginning. The probe uses the stream length and seeks directly to metadata. On forward-only streams, detection consumes up to 132 bytes from the current position, and probing buffers the remaining input in memory. To get both format and metadata from a forward-only stream, call `probe` once and use `info.format`.

The caller retains ownership of the stream. Its position may change. File-open failures, failed seeks and an unexpected EOF inside a known-length input raise `std::ios_base::failure`. Exceptions from the stream buffer propagate to the caller. Truncated image headers return the metadata available within the input.

### Asynchronous probing and cancellation

Include `<aspose/imaging/async_input.hpp>`. The file functions `probe_file_async` and `detect_format_file_async` take a path by value. The stream functions `probe_async` and `detect_format_async` take a `std::shared_ptr<std::istream>`. Each call starts a worker and returns a `std::future`. The worker keeps the stream alive until it finishes. Keep custom stream buffers alive for the same period and wait for completion before using the same stream again.

```cpp
#include <aspose/imaging/async_input.hpp>

aspose::imaging::ImageInfo inspect(const std::filesystem::path& path, std::stop_token stop) {
    auto result = aspose::imaging::probe_file_async(path, stop);
    return result.get();
}
```

The optional token comes from a `std::stop_source`. Call `request_stop()` on that source to cancel. A pre-cancelled call leaves the stream position intact and skips opening the file. Cancellation is cooperative. An in-flight blocking stream operation returns before the worker can observe cancellation. `get()` reports cancellation as a `std::system_error` with code `std::errc::operation_canceled` and propagates I/O errors. Destroying the last future for a running worker can wait for completion.

## Build and install

Build with CMake 3.20 or later and a C++20 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix ./install
```

Pass the absolute installation prefix in `CMAKE_PREFIX_PATH` when configuring a consumer. The package supplies the static library, public headers, C++20 requirement and threading dependency.

```cmake
find_package(AsposeImagingFoss 0.1 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE aspose::imaging)
```

## Packaging and verification

Run `cpack --config build/CPackConfig.cmake -C Release -B build` to create a binary ZIP for the current platform and toolchain. Extract the ZIP and point `CMAKE_PREFIX_PATH` to the directory containing `include` and the installed library.

The release check runs the library tests, builds the ZIP and compiles a separate consumer against the unpacked installation. It compares detection and all metadata fields with C# on 7,133 distinct inputs covering the 14 formats and unknown data. It exercises byte spans, file paths, seekable streams and forward-only streams, including the asynchronous API. GitHub Actions runs this check with GCC and Clang on Linux and MSVC on Windows.

To reproduce it, use Python 3, Git and the .NET 10 SDK alongside the C++ toolchain. Pass a C# checkout containing the pinned revision. The check writes the verified archive to the build directory.

```sh
python verification/verify.py ../Aspose.Imaging.Foss --build-dir build-release
```

## Porting milestones

| Stage | Deliverable | Acceptance check |
| --- | --- | --- |
| 1 (complete) | CMake library and byte-span format detector | Match the C# detector on all 14 formats, short signatures, overlapping signatures and ISO brand boundaries. |
| 2 (complete) | Optional metadata fields and fixed-layout formats | Verify BMP, ICO, PSD, EMF and WMF dimensions, depth, counts and missing fields. |
| 3 (complete) | JPEG and PNG/APNG metadata | Verify marker and chunk traversal, deferred JPEG height and APNG frame counts. |
| 4 (complete) | GIF and WebP metadata | Verify palettes, sub-blocks, RIFF padding and frame counts on truncated animations. |
| 5 (complete) | TIFF and DjVu documents | Verify both TIFF byte orders, directory cycles, bundled documents and page counts. |
| 6 (complete) | DICOM metadata | Verify transfer syntaxes, pixel dimensions and stopping before pixel data. |
| 7 (complete) | AVIF and HEIC metadata | Verify primary item associations, fallback dimensions and 64-bit box sizes. |
| 8 (complete) | File paths and synchronous streams | Verify short reads, I/O errors and seeking past large payloads. |
| 9 (complete) | Asynchronous I/O and cancellation | Verify cancellation before and during reads, reader lifetime and parity with synchronous results. |
| 10 (implemented) | Packaging and release verification | Test GCC, Clang and MSVC, then consume the installed CMake package and compare public API results with C#. |
