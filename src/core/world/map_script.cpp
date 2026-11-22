#include "core/world/map_script.hpp"

#include <cstring>

#include "core/image/zlib_util.hpp"
#include "core/io/byte_reader.hpp"

namespace starhaven::world {

namespace {

using image::detail::inflate_all;

// The same 48-byte container the design tables use, with the unpacked size at
// 0x28 and zero meaning the entry is stored as it is.
constexpr std::size_t kContainerSize = 48;
constexpr std::size_t kUnpackedSizeOffset = 0x28;

bool unwrap(std::span<const std::byte> entry, std::vector<std::uint8_t>& out) {
    if (entry.size() < kContainerSize) {
        return false;
    }
    std::uint32_t unpacked = 0;
    std::memcpy(&unpacked, entry.data() + kUnpackedSizeOffset, sizeof(unpacked));
    const auto body = entry.subspan(kContainerSize);
    if (unpacked == 0) {
        out.assign(reinterpret_cast<const std::uint8_t*>(body.data()),
                   reinterpret_cast<const std::uint8_t*>(body.data()) + body.size());
        return true;
    }
    return inflate_all(body, out) && out.size() == unpacked;
}

}  // namespace

std::optional<ObjectSpawnRequest> parse_object_spawn(const ScriptStep& step) {
    if (step.opcode != kOpcodeSpawnObjects || step.arguments.size() < 22)
        return std::nullopt;
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    ObjectSpawnRequest request;
    request.object_id = reader.read_u32_le();
    request.x = reader.read_i32_le();
    request.y = reader.read_i32_le();
    request.z = reader.read_i32_le();
    request.speed = reader.read_i32_le();
    request.count = reader.read_u8();
    request.scatter = reader.read_u8() != 0;
    return request;
}

std::optional<ScriptItemRequest> parse_script_item(const ScriptStep& step) {
    if (step.opcode != kOpcodeGenerateItem || step.arguments.size() < 6) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    const auto level = reader.read_u8();
    const auto type = reader.read_u8();
    const auto item = reader.read_u32_le();
    return ScriptItemRequest{level, type, item};
}

std::optional<FaceChange> parse_face_bits(const ScriptStep& step) {
    if (step.opcode != kOpcodeSetFaceBits || step.arguments.size() < 9)
        return std::nullopt;
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    FaceChange change;
    change.index = reader.read_u32_le();
    change.mask = reader.read_u32_le();
    change.set = reader.read_u8() != 0;
    return change;
}

std::optional<ScriptSound> parse_script_sound(const ScriptStep& step) {
    if (step.opcode != kOpcodePlaySound || step.arguments.size() < 12) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    ScriptSound sound;
    sound.id = reader.read_u32_le();
    sound.param_a = reader.read_i32_le();
    sound.param_b = reader.read_i32_le();
    return sound;
}

std::optional<ScriptReaction> parse_script_reaction(const ScriptStep& step) {
    if (step.opcode != kOpcodePlayReaction || step.arguments.size() < 2) {
        return std::nullopt;
    }
    return ScriptReaction{step.arguments[0], step.arguments[1]};
}

std::optional<ScriptPicture> parse_script_picture(const ScriptStep& step) {
    if (step.opcode != kOpcodeSetPicture || step.arguments.size() < 9) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    ScriptPicture picture;
    picture.group = reader.read_u32_le();
    picture.slot = reader.read_u32_le();
    for (std::size_t i = 8; i < step.arguments.size(); ++i) {
        const auto byte = step.arguments[i];
        if (byte == 0) {
            return picture;
        }
        // Save records are single tab-separated lines, so a name that cannot
        // sit in one stays unapplied.
        if (byte < 32 || byte > 126 || picture.name.size() >= 32) {
            return std::nullopt;
        }
        picture.name.push_back(static_cast<char>(byte));
    }
    return std::nullopt;
}

std::optional<std::uint32_t> parse_script_npc(const ScriptStep& step) {
    if (step.opcode != kOpcodeSpeakNpc || step.arguments.size() < 4) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    return reader.read_u32_le();
}

std::optional<ScriptGroupFlags> parse_script_group_flags(const ScriptStep& step) {
    if (step.opcode != kOpcodeSetGroupFlags || step.arguments.size() < 13) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    ScriptGroupFlags flags;
    flags.group = reader.read_u32_le();
    flags.slot = reader.read_i32_le();
    flags.mask = reader.read_u32_le();
    flags.set = reader.read_u8() != 0;
    return flags;
}

std::optional<ScriptSkillCheck> parse_script_skill_check(const ScriptStep& step) {
    if (step.opcode != kOpcodeCheckSkill || step.arguments.size() < 7) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    ScriptSkillCheck check;
    check.skill = reader.read_u8();
    check.selector = reader.read_u8();
    check.points = reader.read_u32_le();
    check.sequence = reader.read_u8();
    return check;
}

std::optional<std::uint32_t> parse_decoration_event(const ScriptStep& step) {
    if (step.opcode != kOpcodeSetDecorationEvent || step.arguments.size() < 4) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    return reader.read_u32_le();
}

std::optional<DecorationChange> parse_decoration_change(const ScriptStep& step) {
    if (step.opcode != kOpcodeSetDecoration || step.arguments.size() < 6) {
        return std::nullopt;
    }
    io::ByteReader reader(std::as_bytes(std::span(step.arguments)));
    const auto index = reader.read_i32_le();
    const bool visible = reader.read_u8() != 0;
    std::string name;
    while (!reader.eof()) {
        const auto c = reader.read_u8();
        if (c == 0) {
            if (index < 0) {
                return std::nullopt;
            }
            return DecorationChange{static_cast<std::uint32_t>(index), visible, std::move(name)};
        }
        name += static_cast<char>(c);
    }
    return std::nullopt;  // The name must terminate inside this record.
}

MapScriptError MapScript::parse(std::span<const std::byte> entry, MapScript& out) {
    out.steps_.clear();

    std::vector<std::uint8_t> payload;
    if (!unwrap(entry, payload)) {
        return MapScriptError::BadContainer;
    }

    // Records are `size` then `size` bytes: an id, a sequence number, an
    // opcode and its arguments. All 83 shipped scripts are consumed exactly.
    constexpr std::size_t kHeaderBytes = 4;  // id, sequence, opcode
    std::size_t at = 0;
    while (at < payload.size()) {
        const std::size_t size = payload[at];
        if (size < kHeaderBytes || at + 1 + size > payload.size()) {
            out.steps_.clear();
            return MapScriptError::BadRecord;
        }
        ScriptStep step;
        step.event_id = static_cast<std::uint16_t>(payload[at + 1] | (payload[at + 2] << 8));
        step.sequence = payload[at + 3];
        step.opcode = payload[at + 4];
        step.arguments.assign(payload.begin() + static_cast<std::ptrdiff_t>(at + 5),
                              payload.begin() + static_cast<std::ptrdiff_t>(at + 1 + size));
        out.steps_.push_back(std::move(step));
        at += 1 + size;
    }
    return MapScriptError::None;
}

std::span<const ScriptStep> MapScript::event(std::uint16_t id) const noexcept {
    std::size_t first = steps_.size();
    std::size_t last = steps_.size();
    for (std::size_t i = 0; i < steps_.size(); ++i) {
        if (steps_[i].event_id != id) {
            continue;
        }
        if (first == steps_.size()) {
            first = i;
        }
        last = i + 1;
    }
    if (first == steps_.size()) {
        return {};
    }
    return std::span<const ScriptStep>{steps_.data() + first, last - first};
}

MapScriptError MapStrings::parse(std::span<const std::byte> entry, MapStrings& out) {
    out.strings_.clear();

    std::vector<std::uint8_t> payload;
    if (!unwrap(entry, payload)) {
        return MapScriptError::BadContainer;
    }

    std::string current;
    for (const std::uint8_t c : payload) {
        if (c == 0) {
            out.strings_.push_back(std::move(current));
            current.clear();
            continue;
        }
        current.push_back(static_cast<char>(c));
    }
    // A payload that does not end in a terminator still ends a string.
    if (!current.empty()) {
        out.strings_.push_back(std::move(current));
    }
    return MapScriptError::None;
}

std::string_view MapStrings::at(std::size_t index) const noexcept {
    return index < strings_.size() ? std::string_view(strings_[index]) : std::string_view{};
}

}  // namespace starhaven::world
