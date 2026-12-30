#include "core/world/tile_table.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/image/zlib_util.hpp"
#include "core/io/byte_reader.hpp"
#include "core/world/odm_map.hpp"

namespace starhaven::world {

namespace {

// The stored entry is a 48-byte header followed by a zlib stream, the same
// shape the image entries use. See docs/formats/dtile.md.
constexpr std::size_t kEntryHeaderSize = 48;
constexpr std::size_t kRecordSize = 26;
constexpr std::size_t kNameSize = 16;

}  // namespace

TileTableError TileTable::parse(std::span<const std::byte> entry, TileTable& out) {
    out.entries_.clear();
    if (entry.size() <= kEntryHeaderSize) {
        return TileTableError::TooSmall;
    }

    std::vector<std::uint8_t> raw;
    if (!image::detail::inflate_all(entry.subspan(kEntryHeaderSize), raw)) {
        return TileTableError::NotCompressed;
    }
    if (raw.size() < 4) {
        return TileTableError::BadCount;
    }

    io::ByteReader r(std::as_bytes(std::span<const std::uint8_t>(raw)));
    const std::uint32_t count = r.read_u32_le();
    if (!r.ok()) {
        return TileTableError::BadCount;
    }

    // The count must account for the payload exactly. A table claiming more
    // records than the buffer holds is rejected rather than truncated, so a
    // corrupt entry cannot yield a partly-populated table that silently
    // renders the wrong ground.
    if (static_cast<std::size_t>(count) * kRecordSize + 4U != raw.size()) {
        return TileTableError::BadCount;
    }

    out.entries_.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        TileTableEntry e;
        if (!r.read_fixed_string(kNameSize, e.name)) {
            return TileTableError::BadCount;
        }
        e.unknown_a = r.read_u16_le();
        e.unknown_b = r.read_u16_le();
        e.group = r.read_u16_le();
        e.section = r.read_u16_le();
        e.attributes = r.read_u16_le();
        if (!r.ok()) {
            return TileTableError::BadCount;
        }
        out.entries_.push_back(std::move(e));
    }
    return TileTableError::None;
}

const TileTableEntry* TileTable::at(std::size_t row) const noexcept {
    return row < entries_.size() ? &entries_[row] : nullptr;
}

const TileTableEntry* TileTable::for_map(const OdmHeader& header,
                                         std::uint8_t tile) const noexcept {
    // 1.2, 0x46e21d: three 36-slot ranges followed by the remaining slots.
    if (tile < 90)
        return at(tile);
    const std::size_t slot = tile - 90;
    const auto block = std::min<std::size_t>(slot / 36, 3);
    const auto offset = header.tilesets[block].offset;
    if (offset < 0)
        return nullptr;
    return at(static_cast<std::size_t>(offset) + slot - 36 * block);
}

std::optional<std::uint8_t> TileTable::water_base(const OdmHeader& header,
                                                  std::uint8_t edge) const noexcept {
    constexpr unsigned kWater = 2;
    constexpr unsigned kEdge = 256;
    const auto* row = for_map(header, edge);
    if (row == nullptr || row->name.empty() || (row->attributes & kEdge) == 0)
        return std::nullopt;
    for (std::size_t i = 0; i < 256; ++i) {
        const auto* base = for_map(header, static_cast<std::uint8_t>(i));
        if (base && row->group == base->group && !base->name.empty() &&
            (base->attributes & (kWater | kEdge)) == kWater)
            return static_cast<std::uint8_t>(i);
    }
    return std::nullopt;
}

}  // namespace starhaven::world
