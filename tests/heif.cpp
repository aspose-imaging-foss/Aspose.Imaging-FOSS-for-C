#include <aspose/imaging/image_info.hpp>

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using aspose::imaging::ImageFormat;
using aspose::imaging::ImageInfo;
using Buffer = std::vector<std::uint8_t>;
using enum ImageFormat;
using std::nullopt;

void append(Buffer& dst, const Buffer& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

void word(Buffer& dst, std::uint32_t value) {
    for (unsigned shift : {24, 16, 8, 0}) dst.push_back(static_cast<std::uint8_t>(value >> shift));
}

Buffer box(std::string_view name, const Buffer& payload) {
    Buffer result;
    word(result, static_cast<std::uint32_t>(8 + payload.size()));
    result.insert(result.end(), name.begin(), name.end());
    append(result, payload);
    return result;
}

Buffer ispe(std::uint32_t w, std::uint32_t h) {
    Buffer payload(4);
    word(payload, w);
    word(payload, h);
    return box("ispe", payload);
}

Buffer metadata(const Buffer& props, const Buffer& pitm = {}, Buffer associations = {}) {
    append(associations, box("ipco", props));
    Buffer meta(4);
    append(meta, box("iprp", associations));
    append(meta, pitm);
    return box("meta", meta);
}

void expect(const Buffer& metadata_boxes, ImageInfo expected, std::string_view label) {
    const std::string_view brand = expected.format == Heic ? "heic" : "avif";
    Buffer ftyp(brand.begin(), brand.end());
    ftyp.resize(8);
    auto file = box("ftyp", ftyp);
    append(file, metadata_boxes);
    const auto info = aspose::imaging::probe(file);
    if (info.format != expected.format || info.width != expected.width ||
        info.height != expected.height || info.bit_depth || info.frame_count) {
        std::cerr << label << " failed at length " << file.size() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void primary_item() {
    auto props = ispe(900, 800);
    append(props, box("colr", {}));
    append(props, ispe(20, 15));
    const auto pitm = box("pitm", {0,0,0,0, 0,7});
    auto associations = box("ipma", {0,0,0,0, 0,0,0,1, 0,7,2,1}); // Truncated primary entry.
    append(associations, box("ipma", {0,0,0,0, 0,0,0,2, 0,1,1,1, 0,7,4,0,2,0x83,1}));
    for (auto format : {Avif, Heic})
        expect(metadata(props, pitm, associations), {format, 20, 15}, "first associated ispe");

    props.clear();
    for (unsigned i = 0; i < 256; ++i) append(props, box("free", {}));
    append(props, ispe(23, 17)); // Index 257.
    append(props, ispe(900, 800));
    const auto wide_pitm = box("pitm", {1,0,0,0, 0,1,0,7});
    const auto wide_ipma = box("ipma", {1,0,0,1, 0,0,0,2, 0,0,0,7,1,0x81,2, 0,1,0,7,1,0x81,1});
    expect(metadata(props, wide_pitm, wide_ipma), {Heic, 23, 17}, "wide item and property indices");
}

void fallback_and_limits() {
    auto props = ispe(1000000, 2000000);
    append(props, ispe(2000000, 1000000));
    expect(metadata(props), {Avif, 2000000, 1000000}, "last largest area");
    append(props, ispe(0xffffffffu, 1000000));
    expect(metadata(props), {Heic, nullopt, 1000000}, "out-of-range width");

    props = ispe(90, 80);
    const auto free_box = box("free", {});
    for (unsigned i = 1; i < 32767; ++i) append(props, free_box);
    append(props, ispe(901, 801));
    expect(metadata(props), {Heic, 90, 80}, "property index limit");

    props = ispe(5, 4);
    auto oversized = ispe(999, 999);
    oversized.resize(73);
    oversized[3] = 73;
    append(props, oversized);
    append(props, ispe(90, 80));
    Buffer primary{0,0,0,0, 0,1};
    Buffer associations{0,0,0,0, 0,0,0,1, 0,1,1,1};
    associations.resize(1024 * 1024);
    expect(metadata(props, box("pitm", primary), box("ipma", associations)), {Heic, 5, 4}, "maximum ipma length");
    associations.push_back(0);
    expect(metadata(props, box("pitm", primary), box("ipma", associations)), {Heic, 90, 80}, "oversized ipma");
    primary.resize(65);
    associations.resize(12);
    expect(metadata(props, box("pitm", primary), box("ipma", associations)), {Heic, 90, 80}, "oversized pitm");
}

void box_sizes() {
    auto meta = metadata(ispe(640, 480));
    auto extended = meta;
    extended[3] = 1;
    extended.insert(extended.begin() + 8, 8, 0xff); // Extended size exceeds the addressable span.
    expect(extended, {Avif, 640, 480}, "extended size clamped to file");
    extended.pop_back();
    expect(extended, {Avif}, "truncated extended box");

    --meta[3];
    expect(meta, {Avif}, "height byte outside parent");
    meta[3] = 0;
    expect(meta, {Avif, 640, 480}, "zero size extends to parent end");

    auto invalid = box("free", {});
    invalid[3] = 1;
    word(invalid, 0);
    word(invalid, 15);
    append(invalid, meta);
    expect(invalid, {Heic}, "extended size smaller than header");
}
} // namespace

int main() {
    primary_item();
    fallback_and_limits();
    box_sizes();
}
