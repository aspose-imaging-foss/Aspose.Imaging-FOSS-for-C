#include "documents.hpp"
#include "header_values.hpp"

#include <algorithm>
#include <array>

namespace aspose::imaging::detail {
namespace {
using Bytes = std::span<const std::uint8_t>;
constexpr std::int32_t max_ifds = 65536;

struct Tiff {
    Bytes data;
    decltype(&be16) u16;
    decltype(&be32) u32;

    bool has_directory(std::uint32_t offset) const noexcept {
        return offset != 0 && offset < data.size() && data.size() - offset >= 2;
    }

    // An IFD counts as soon as its entry count is readable. A truncated table
    // has no readable link to a subsequent directory.
    std::uint32_t next(std::uint32_t offset) const noexcept {
        if (offset == 0) return 0;
        const auto dir = data.subspan(offset);
        const auto link = 2 + std::size_t{12} * u16(dir, 0);
        if (dir.size() < link + 4) return 0;
        const auto target = u32(dir, link);
        return has_directory(target) ? target : 0;
    }

    std::optional<std::int32_t> first_value(Bytes entry) const noexcept {
        const auto type = u16(entry, 2);
        const auto count = u32(entry, 4);
        if ((type != 3 && type != 4) || count == 0) return std::nullopt;
        const std::size_t size = type == 3 ? 2 : 4;
        auto value = entry.subspan(8);
        if (count > 4 / size) {
            const auto offset = u32(value, 0);
            if (offset > data.size() || data.size() - offset < size) return std::nullopt;
            value = data.subspan(offset);
        }
        return positive(size == 2 ? u16(value, 0) : u32(value, 0));
    }

    std::int32_t page_count(std::uint32_t first) const noexcept {
        // Floyd's cycle detection keeps the noexcept probe allocation-free.
        auto slow = first;
        auto fast = first;
        for (std::int32_t pages = 1; pages <= max_ifds; ++pages) {
            slow = next(slow);
            if (slow == 0) return pages;
            fast = next(next(fast));
            if (slow != fast) continue;

            // Count the cycle once, then count the prefix leading to its entry.
            std::int32_t distinct = 1;
            for (auto p = next(slow); p != slow; p = next(p)) ++distinct;
            for (auto p = first; p != slow; p = next(p)) {
                slow = next(slow);
                ++distinct;
            }
            return std::min(distinct, max_ifds);
        }
        return max_ifds;
    }
};

struct Chunk {
    std::string_view id;
    Bytes available;
    std::uint64_t start;
    std::uint32_t size;
};

std::optional<Chunk> next_chunk(Bytes data, std::uint64_t& pos, std::uint64_t end) noexcept {
    const auto limit = std::min<std::uint64_t>(end, data.size());
    if (pos > limit || limit - pos < 8) return std::nullopt;
    const auto bytes = data.subspan(static_cast<std::size_t>(pos));
    const auto size = be32(bytes, 4);
    const auto start = pos + 8;
    pos = size == 0 ? end : start + size + (size % 2);
    // A readable prefix of a truncated payload can already contain dimensions.
    return Chunk{chunk_type(bytes, 0), bytes.subspan(8), start, size};
}

void page_dimensions(Bytes data, std::uint64_t pos, std::uint64_t end, ImageInfo& info) noexcept {
    info.width.reset();
    info.height.reset();
    while (const auto chunk = next_chunk(data, pos, end)) {
        if (chunk->id != "INFO" || chunk->size < 4) continue;
        if (chunk->available.size() >= 4) {
            info.width = positive(be16(chunk->available, 0));
            info.height = positive(be16(chunk->available, 2));
        }
        return;
    }
}
} // namespace

void read_tiff(Bytes data, ImageInfo& info) noexcept {
    const bool big = data[0] == 'M';
    const Tiff tiff{data, big ? be16 : le16, big ? be32 : le32};
    // The reference zero-fills missing bytes of the initial offset.
    std::array<std::uint8_t, 4> field{};
    const auto prefix = data.subspan(4);
    std::copy_n(prefix.begin(), std::min(prefix.size(), field.size()), field.begin());
    const auto first = tiff.u32(field, 0);
    if (!tiff.has_directory(first)) return;
    const auto dir = data.subspan(first);
    const auto count = tiff.u16(dir, 0);
    auto entries = dir.subspan(2);
    for (unsigned i = 0; i < count && entries.size() >= 12; ++i) {
        const auto entry = entries.first(12);
        switch (tiff.u16(entry, 0)) {
        case 256: info.width = tiff.first_value(entry); break;
        case 257: info.height = tiff.first_value(entry); break;
        case 258: info.bit_depth = tiff.first_value(entry); break;
        }
        entries = entries.subspan(12);
    }
    info.frame_count = tiff.page_count(first);
}

void read_djvu(Bytes data, ImageInfo& info) noexcept {
    if (data.size() < 16) return;
    const auto form = chunk_type(data, 12);
    const auto end = std::uint64_t{12} + be32(data, 8);
    std::uint64_t pos = 16;
    if (form == "DJVU") {
        page_dimensions(data, pos, end, info);
        info.frame_count = 1;
        return;
    }
    if (form != "DJVM") return;
    bool bundled = false;
    std::int32_t pages = 0;
    while (const auto chunk = next_chunk(data, pos, end)) {
        if (chunk->id == "DIRM") {
            bundled = chunk->size != 0 && !chunk->available.empty() && (chunk->available[0] & 0x80);
        } else if (chunk->id == "FORM" && chunk->available.size() >= 4 && chunk_type(chunk->available, 0) == "DJVU") {
            ++pages;
            if (!info.width) page_dimensions(data, chunk->start + 4, chunk->start + chunk->size, info);
        }
    }
    if (bundled && end <= data.size()) info.frame_count = positive(pages);
}
} // namespace aspose::imaging::detail
