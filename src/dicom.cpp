#include "dicom.hpp"
#include "header_values.hpp"

namespace aspose::imaging::detail {
namespace {
enum class Syntax { explicit_little, implicit_little, explicit_big };

bool uses_long_length(std::string_view vr) {
    return vr == "OB" || vr == "OW" || vr == "OF" || vr == "OD" || vr == "OL" ||
           vr == "SQ" || vr == "UC" || vr == "UR" || vr == "UT" || vr == "UN";
}

// The cursor starts at the tag. Advance only when the entire element fits.
bool take_element(Bytes& data, Syntax syntax, Bytes& value) {
    if (data.size() < 8) return false;
    std::uint64_t header = 8;
    std::uint32_t length;
    if (syntax == Syntax::implicit_little) {
        length = le32(data, 4);
    } else {
        const bool big = syntax == Syntax::explicit_big;
        std::array<std::uint8_t, 2> field;
        data.read(4, field);
        std::string_view vr{reinterpret_cast<const char*>(field.data()), field.size()};
        if (uses_long_length(vr)) {
            header = 12;
            if (data.size() < header) return false;
            length = big ? be32(data, 8) : le32(data, 8);
        } else {
            length = big ? be16(data, 6) : le16(data, 6);
        }
    }
    if (length == 0xffffffffu || length > data.size() - header) return false;
    value = data.subspan(header, length);
    data = data.subspan(header + length);
    return true;
}

Syntax syntax_from_uid(Bytes value) {
    std::array<std::uint8_t, 64> field;
    const auto size = static_cast<std::size_t>(value.size());
    value.read(0, std::span(field).first(size));
    std::string_view uid{reinterpret_cast<const char*>(field.data()), size};
    while (!uid.empty() && (uid.back() == '\0' || uid.back() == ' ')) uid.remove_suffix(1);
    if (uid == "1.2.840.10008.1.2") return Syntax::implicit_little;
    if (uid == "1.2.840.10008.1.2.2") return Syntax::explicit_big;
    return Syntax::explicit_little;
}
} // namespace

void read_dicom(Bytes data, ImageInfo& info) {
    data = data.subspan(132); // Detection guarantees the preamble and DICM signature.
    auto syntax = Syntax::explicit_little;
    Bytes value;
    while (data.size() >= 4 && le16(data, 0) == 0x0002) {
        const auto element = le16(data, 2);
        if (!take_element(data, Syntax::explicit_little, value)) return;
        if (element == 0x0010) {
            if (value.size() > 64) return;
            syntax = syntax_from_uid(value);
        }
    }

    const auto read_word = syntax == Syntax::explicit_big ? be16 : le16;
    std::optional<std::uint16_t> rows, columns, bits_allocated;
    for (unsigned i = 0; i < 100000 && data.size() >= 4; ++i) {
        const auto group = read_word(data, 0);
        const auto element = read_word(data, 2);
        if (group == 0x7fe0 && element == 0x0010) break; // Pixel Data
        if (!take_element(data, syntax, value)) break;
        if (group != 0x0028 || value.size() != 2) continue;
        switch (element) {
        case 0x0010: rows = read_word(value, 0); break;
        case 0x0011: columns = read_word(value, 0); break;
        case 0x0100: bits_allocated = read_word(value, 0); break;
        }
        if (rows && columns && bits_allocated) break;
    }
    info.height = positive(rows.value_or(0));
    info.width = positive(columns.value_or(0));
    info.bit_depth = positive(bits_allocated.value_or(0));
}

} // namespace aspose::imaging::detail
