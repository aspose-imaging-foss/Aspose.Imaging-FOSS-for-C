#include <aspose/imaging/image_info.hpp>

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
using aspose::imaging::ImageFormat;
using aspose::imaging::ImageInfo;
using namespace std::string_view_literals;
using std::nullopt;
using Buffer = std::vector<std::uint8_t>;

constexpr auto row = "\x28\0\x10\0US\x02\0\x01\x02"sv;
constexpr auto column = "\x28\0\x11\0US\x02\0\x02\x03"sv;
constexpr auto bits = "\x28\0\0\x01US\x02\0\x10\0"sv;
constexpr auto dicom = ImageFormat::Dicom;

void append(Buffer& data, std::string_view bytes) {
    data.insert(data.end(), bytes.begin(), bytes.end());
}

Buffer file() {
    Buffer data(128);
    append(data, "DICM");
    return data;
}

void append_uid(Buffer& data, std::string_view uid) {
    append(data, "\x02\0\x10\0UI"sv);
    data.push_back(static_cast<std::uint8_t>(uid.size()));
    data.push_back(0);
    append(data, uid);
}

void expect(const Buffer& data, ImageInfo expected, std::string_view label) {
    const auto info = aspose::imaging::probe(data);
    if (info.format != expected.format || info.width != expected.width ||
        info.height != expected.height || info.bit_depth != expected.bit_depth || info.frame_count) {
        std::cerr << label << " failed at length " << data.size() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void transfer_syntaxes() {
    for (auto uid : {""sv, "1.2.840.10008.1.2.1"sv, "1.2.840.10008.1.2.4.50"sv}) {
        auto data = file();
        if (!uid.empty()) append_uid(data, uid);
        append(data, column);
        append(data, bits);
        append(data, row);
        expect(data, {dicom, 770, 513, 16}, "explicit little endian");
    }
    auto implicit = file();
    append_uid(implicit, "1.2.840.10008.1.2 \0"sv);
    append(implicit, "\x28\0\x10\0\x02\0\0\0\x01\x02"sv);
    append(implicit, "\x28\0\x11\0\x02\0\0\0\x02\x03"sv);
    append(implicit, "\x28\0\0\x01\x02\0\0\0\x10\0"sv);
    expect(implicit, {dicom, 770, 513, 16}, "implicit little endian");

    auto big = file();
    append_uid(big, "1.2.840.10008.1.2");
    append_uid(big, "1.2.840.10008.1.2.2\0 "sv);
    append(big, "\x02\0\x12\0OB\0\0\x04\0\0\0meta"sv);
    for (auto vr : {"OB", "OW", "OF", "OD", "OL", "SQ", "UC", "UR", "UT", "UN"}) {
        append(big, "\0\x08\0\x01"sv);
        append(big, vr);
        append(big, "\0\0\0\0\0\x0a"sv);
        append(big, "\0\x28\0\x11US\0\x02\0\x2a"sv); // Nested bytes must be skipped.
    }
    append(big, "\0\x28\0\x10US\0\x02\x02\x01"sv);
    expect(big, {dicom, nullopt, 513}, "big-endian long lengths");
    append(big, "\0\x28\0\x11US\0\x02\x03\x02"sv);
    append(big, "\0\x28\x01\0US\0\x02\0\x10"sv);
    expect(big, {dicom, 770, 513, 16}, "explicit big endian");
    big.pop_back();
    expect(big, {dicom, 770, 513}, "incomplete value");
}

void boundaries() {
    for (auto stop : {"\xe0\x7f\x10\0OW\0\0\0\0\0\0"sv,
                      "\x08\0\x11\x11SQ\0\0\xff\xff\xff\xff"sv,
                      "\x08\0\x11\x11OB\0\0\xfe\xff\xff\xff"sv}) {
        auto data = file();
        append(data, row);
        append(data, stop);
        append(data, column);
        expect(data, {dicom, nullopt, 513}, "dataset stop");
    }

    for (auto length : {64, 65}) {
        auto data = file();
        append_uid(data, std::string(length, ' '));
        append(data, row);
        expect(data, length == 64 ? ImageInfo{dicom, nullopt, 513} : ImageInfo{dicom}, "UID limit");
    }
    auto data = file();
    append(data, "\x28\0\x10\0US\x04\0\x05\0\0\0"sv);
    expect(data, {dicom}, "wrong value length");
    append(data, row);
    append(data, "\x28\0\x10\0US\x02\0\0\0"sv);
    append(data, bits);
    append(data, column);
    append(data, row);
    expect(data, {dicom, 770, nullopt, 16}, "zero counts as a seen field");

    data = file();
    for (unsigned i = 0; i < 99999; ++i) append(data, "\x08\0\x01\0LO\0\0"sv);
    append(data, row);
    append(data, column);
    expect(data, {dicom, nullopt, 513}, "dataset element limit");
}
} // namespace

int main() {
    transfer_syntaxes();
    boundaries();
}
