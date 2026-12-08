#include "heif.hpp"
#include "header_values.hpp"

#include <algorithm>
#include <bitset>

namespace aspose::imaging::detail {
namespace {
constexpr std::size_t max_property_index = 0x7fff;
using PropertyIndices = std::bitset<max_property_index + 1>;

struct Box {
    ChunkType type;
    Bytes payload;
};

std::optional<Box> next_box(Bytes& siblings) {
    if (siblings.size() < 8) return std::nullopt;
    const auto type = chunk_type(siblings, 4);
    std::uint64_t size = be32(siblings, 0);
    std::size_t header = 8;
    if (size == 0) {
        size = siblings.size();
    } else if (size == 1) {
        header = 16;
        if (siblings.size() < header) return std::nullopt;
        size = (std::uint64_t{be32(siblings, 8)} << 32) | be32(siblings, 12);
    }
    if (size < header) return std::nullopt;
    const auto end = std::min(size, siblings.size());
    const auto payload = siblings.subspan(header, end - header);
    siblings = siblings.subspan(end);
    return Box{type, payload};
}

Bytes find_child(Bytes siblings, std::string_view type) {
    while (const auto box = next_box(siblings)) {
        if (box->type == type) return box->payload;
    }
    return {};
}

std::optional<std::uint32_t> primary_id(Bytes meta_children) {
    const auto pitm = find_child(meta_children, "pitm");
    if (pitm.size() < 6 || pitm.size() > 64) return std::nullopt;
    if (pitm[0] == 0) return be16(pitm, 4);
    if (pitm.size() < 8) return std::nullopt;
    return be32(pitm, 4);
}

// Return the first usable property in the primary item's first entry in this ipma.
std::optional<unsigned> associated_index(Bytes data, std::uint32_t primary,
                                         const PropertyIndices& valid) {
    if (data.size() < 8 || data.size() > 1024 * 1024) return std::nullopt;
    const std::size_t id_size = data[0] == 0 ? 2 : 4;
    const std::size_t index_size = (data[3] & 1) ? 2 : 1;
    const auto count = be32(data, 4);
    data = data.subspan(8);
    for (std::uint32_t i = 0; i < count; ++i) {
        if (data.size() < id_size + 1) return std::nullopt;
        const auto id = id_size == 2 ? be16(data, 0) : be32(data, 0);
        const auto bytes = data[id_size] * index_size;
        data = data.subspan(id_size + 1);
        if (bytes > data.size()) return std::nullopt;
        if (id == primary) {
            for (std::size_t pos = 0; pos < bytes; pos += index_size) {
                const unsigned index = index_size == 2 ? be16(data, pos) & 0x7fff : data[pos] & 0x7f;
                if (valid[index]) return index;
            }
            return std::nullopt;
        }
        data = data.subspan(bytes);
    }
    return std::nullopt;
}
} // namespace

void read_heif(Bytes data, ImageInfo& info) {
    const auto meta = find_child(data, "meta");
    if (meta.size() < 4) return;
    const auto children = meta.subspan(4); // FullBox version and flags precede the children.
    auto iprp = find_child(children, "iprp");
    const auto ipco = find_child(iprp, "ipco");
    auto properties = ipco;
    PropertyIndices valid;
    Bytes chosen;
    std::uint64_t largest_area = 0;
    for (unsigned index = 1; index <= max_property_index; ++index) {
        const auto box = next_box(properties);
        if (!box) break;
        const auto payload = box->payload;
        if (box->type != "ispe" || payload.size() < 12 || payload.size() > 64) continue;
        valid[index] = true;
        const auto area = std::uint64_t{be32(payload, 4)} * be32(payload, 8);
        if (area >= largest_area) {
            largest_area = area;
            chosen = payload;
        }
    }
    if (chosen.empty()) return;
    if (const auto primary = primary_id(children)) {
        while (const auto box = next_box(iprp)) {
            if (box->type != "ipma") continue;
            if (const auto index = associated_index(box->payload, *primary, valid)) {
                // Revisit the indexed property instead of storing every ispe payload.
                properties = ipco;
                for (unsigned i = 0; i < *index; ++i) {
                    const auto property = next_box(properties);
                    if (!property) return;
                    chosen = property->payload;
                }
                if (chosen.size() < 12) return;
                break;
            }
        }
    }
    info.width = positive(be32(chosen, 4));
    info.height = positive(be32(chosen, 8));
}

} // namespace aspose::imaging::detail
