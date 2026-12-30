#ifndef STARHAVEN_CORE_WORLD_TILE_TABLE_HPP
#define STARHAVEN_CORE_WORLD_TILE_TABLE_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace starhaven::world {
struct OdmHeader;

// One row of the global ground-tile table (`DTILE.BIN`). See
// docs/formats/dtile.md.
struct TileTableEntry {
    std::string name;              // BITMAPS.LOD entry name; may be empty
    std::uint16_t unknown_a = 0;   // zero in every observed record
    std::uint16_t unknown_b = 0;   // zero in every observed record
    std::uint16_t group = 0;       // tileset group id, matches the ODM header
    std::uint16_t section = 0;     // ordinal within the group; not a pixel index
    std::uint16_t attributes = 0;  // includes water (2) and water edge (256)
};

enum class TileTableError {
    None,
    TooSmall,       // fewer bytes than the 48-byte entry header needs
    NotCompressed,  // the inner zlib stream is missing or malformed
    BadCount,       // record count disagrees with the decompressed length
};

// The global tile table. Map-local slots can reference any of its rows.
//
// Parses the raw `DTILE.BIN` entry exactly as stored in `icons.lod`: a
// 48-byte header followed by a zlib stream, which inflates to a u32 record
// count and that many 26-byte records.
class TileTable {
public:
    TileTable() = default;

    // `entry` is the raw stored bytes of the archive's DTILE.BIN entry.
    [[nodiscard]] static TileTableError parse(std::span<const std::byte> entry, TileTable& out);

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] const std::vector<TileTableEntry>& entries() const noexcept { return entries_; }

    [[nodiscard]] const TileTableEntry* at(std::size_t row) const noexcept;
    [[nodiscard]] const TileTableEntry* for_map(const OdmHeader& header,
                                                std::uint8_t tile) const noexcept;
    // Return a local slot, suitable for the terrain mesh and water animation.
    [[nodiscard]] std::optional<std::uint8_t> water_base(const OdmHeader& header,
                                                         std::uint8_t edge) const noexcept;

private:
    std::vector<TileTableEntry> entries_;
};

}  // namespace starhaven::world

#endif  // STARHAVEN_CORE_WORLD_TILE_TABLE_HPP
