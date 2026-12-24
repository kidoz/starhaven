#include "game/save_repository.hpp"
#include "core/io/resource_limits.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <ranges>
#include <sstream>
#include <utility>

#include "game/clock.hpp"  // kMinutesPerDay, the day the metadata reports

namespace starhaven::game {
namespace {

using io::kMaxSaveBytes;

// Exclusive directory creation keeps simultaneous writers' work separate.
// Stage on the destination filesystem so rename is a single replacement.
struct StagingDirectory {
    explicit StagingDirectory(std::filesystem::path stage) : path(std::move(stage)) {}
    StagingDirectory(StagingDirectory&&) = delete;
    StagingDirectory& operator=(StagingDirectory&&) = delete;
    StagingDirectory(const StagingDirectory&) = delete;
    StagingDirectory& operator=(const StagingDirectory&) = delete;

    std::filesystem::path path;
    ~StagingDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

[[nodiscard]] bool equal_ascii_case(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char left, char right) {
               return std::tolower(static_cast<unsigned char>(left)) ==
                      std::tolower(static_cast<unsigned char>(right));
           });
}

[[nodiscard]] bool read_version(std::string_view text, int& version) {
    const auto end = text.find('\n');
    std::istringstream header(std::string{text.substr(0, end)});
    std::string magic;
    return static_cast<bool>(header >> magic >> version) && magic == kSaveMagic;
}

}  // namespace

SaveRepository::SaveRepository(std::filesystem::path directory, std::vector<SaveMapInfo> maps,
                               std::optional<std::filesystem::path> legacy_directory)
    : directory_(std::move(directory)), maps_(std::move(maps)),
      legacy_directory_(std::move(legacy_directory)) {}

std::filesystem::path SaveRepository::path_for_slot(int slot) const {
    if (slot <= 1) {
        return directory_ / "starhaven.save";
    }
    return directory_ / ("starhaven-" + std::to_string(slot) + ".save");
}

std::filesystem::path SaveRepository::path_for_read(int slot) const {
    std::filesystem::path primary = path_for_slot(slot);
    std::error_code error;
    const bool primary_exists = std::filesystem::exists(primary, error);
    if (slot != 1 || !legacy_directory_ || error || primary_exists) {
        return primary;
    }
    return *legacy_directory_ / "starhaven.save";
}

const SaveMapInfo* SaveRepository::find_map(std::string_view file_name) const noexcept {
    const auto found = std::ranges::find_if(
        maps_, [&](const SaveMapInfo& map) { return equal_ascii_case(map.file_name, file_name); });
    return found == maps_.end() ? nullptr : &*found;
}

bool SaveRepository::save(int slot, const SaveState& state) const {
    namespace fs = std::filesystem;
    if (slot < 1 || slot > kSaveSlotCount || find_map(state.map_file) == nullptr)
        return false;
    const auto text = save_text(state);
    SaveState checked;
    if (text.size() > kMaxSaveBytes || !parse_save(text, checked) || save_text(checked) != text)
        return false;

    const auto target = path_for_slot(slot);
    const auto stage =
        directory_ /
        (".writing-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!fs::create_directory(stage, error))
        return false;
    const StagingDirectory cleanup{stage};
    const auto candidate = stage / "new";
    std::ofstream file(candidate, std::ios::binary);
    file << text;
    file.flush();
    file.close();
    if (!file || fs::file_size(candidate, error) != text.size() || error)
        return false;
    const bool replacing = fs::exists(target, error);
    if (error)
        return false;
    if (replacing) {
        const auto previous = stage / "previous";
        if (!fs::copy_file(target, previous, error))
            return false;
        auto backup = target;
        backup += ".bak";
        fs::rename(previous, backup, error);
        if (error)
            return false;
    }
    fs::rename(candidate, target, error);
    return !error;
}

SaveSlotInfo SaveRepository::load(int slot, SaveState& out) const {
    SaveSlotInfo info;
    info.slot = slot;
    if (slot < 1 || slot > kSaveSlotCount) {
        info.status = SaveSlotStatus::Corrupt;
        info.message = "Invalid slot number";
        return info;
    }

    std::ifstream file(path_for_read(slot), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        info.status = SaveSlotStatus::Empty;
        info.message = "Empty slot";
        return info;
    }
    const std::streamoff bytes = file.tellg();
    if (bytes < 0 || std::cmp_greater(bytes, kMaxSaveBytes)) {
        info.status = SaveSlotStatus::Corrupt;
        info.message = "Invalid save size";
        return info;
    }
    std::string text(static_cast<std::size_t>(bytes), '\0');
    file.seekg(0);
    if (!file.read(text.data(), bytes)) {
        info.status = SaveSlotStatus::Corrupt;
        info.message = "Save could not be read";
        return info;
    }
    int version = 0;
    if (!read_version(text, version)) {
        info.status = SaveSlotStatus::Corrupt;
        info.message = "Not a StarHaven save";
        return info;
    }
    if (version < kOldestSaveVersion || version > kSaveVersion) {
        info.status = SaveSlotStatus::UnsupportedVersion;
        info.message = "Unsupported save version " + std::to_string(version);
        return info;
    }

    SaveState candidate;
    if (!parse_save(text, candidate)) {
        info.status = SaveSlotStatus::Corrupt;
        info.message = "Save data is corrupt";
        return info;
    }
    info.map_file = candidate.map_file;
    const SaveMapInfo* map = find_map(candidate.map_file);
    if (map == nullptr) {
        info.status = SaveSlotStatus::MissingMap;
        info.map_name = candidate.map_file;
        info.message = "Map is not present in this installation";
        return info;
    }

    info.status = SaveSlotStatus::Valid;
    info.map_name = map->display_name.empty() ? map->file_name : map->display_name;
    info.day = candidate.minutes / kMinutesPerDay + 1;
    info.message = "Ready to load";
    out = std::move(candidate);
    return info;
}

SaveSlotInfo SaveRepository::inspect(int slot) const {
    SaveState ignored;
    return load(slot, ignored);
}

std::array<SaveSlotInfo, kSaveSlotCount> SaveRepository::inspect_all() const {
    std::array<SaveSlotInfo, kSaveSlotCount> slots;
    for (int slot = 1; slot <= kSaveSlotCount; ++slot) {
        slots[static_cast<std::size_t>(slot - 1)] = inspect(slot);
    }
    return slots;
}

std::string_view save_slot_status_name(SaveSlotStatus status) noexcept {
    switch (status) {
    case SaveSlotStatus::Empty:
        return "empty";
    case SaveSlotStatus::Corrupt:
        return "corrupt";
    case SaveSlotStatus::UnsupportedVersion:
        return "unsupported";
    case SaveSlotStatus::MissingMap:
        return "missing map";
    case SaveSlotStatus::Valid:
        return "valid";
    }
    return "unknown";
}

}  // namespace starhaven::game
