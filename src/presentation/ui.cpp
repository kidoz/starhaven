#include "core/lod/lod_archive.hpp"
#include "game/completion.hpp"
#include "game/enchant.hpp"
#include "game/game_session.hpp"
#include "game/inspect.hpp"
#include "game/interiors.hpp"
#include "game/sprites.hpp"
#include "game/temple.hpp"
#include "game/text.hpp"
#include "game/training.hpp"
#include "presentation/views.hpp"
#include <utility>
namespace starhaven::presentation {
void draw_border(render::Framebuffer& framebuffer, int x, int y, int width, int height,
                 render::Color color) {
    auto pixels = framebuffer.color();
    const auto put = [&](int px, int py) {
        if (px < 0 || py < 0 || px >= framebuffer.width() || py >= framebuffer.height()) {
            return;
        }
        const auto offset = (static_cast<std::size_t>(py) * framebuffer.width() + px) * 4;
        pixels[offset] = color.r;
        pixels[offset + 1] = color.g;
        pixels[offset + 2] = color.b;
        pixels[offset + 3] = color.a;
    };
    for (int px = x; px < x + width; ++px) {
        put(px, y);
        put(px, y + height - 1);
    }
    for (int py = y; py < y + height; ++py) {
        put(x, py);
        put(x + width - 1, py);
    }
}

void fill_rect(render::Framebuffer& framebuffer, int x, int y, int width, int height,
               render::Color color) {
    auto pixels = framebuffer.color();
    for (int py = std::max(y, 0); py < std::min(y + height, framebuffer.height()); ++py) {
        for (int px = std::max(x, 0); px < std::min(x + width, framebuffer.width()); ++px) {
            const auto offset = (static_cast<std::size_t>(py) * framebuffer.width() + px) * 4;
            pixels[offset] = color.r;
            pixels[offset + 1] = color.g;
            pixels[offset + 2] = color.b;
            pixels[offset + 3] = color.a;
        }
    }
}

void Controls::button(render::Framebuffer& fb, const image::Font& font, render::Viewport bounds,
                      std::string_view label, Command command, bool selected) {
    const auto [x, y, w, h] = bounds;
    const render::Color gold{244, 210, 137, 255};
    fill_rect(fb, x, y, w, h,
              selected ? render::Color{69, 55, 34, 255} : render::Color{25, 41, 57, 255});
    draw_border(fb, x, y, w, h, selected ? gold : render::Color{130, 113, 83, 255});
    const auto text = game::fit_text(font, label, w - 6);
    game::draw_text(fb, font, x + (w - font.text_width(text)) / 2, y + (h - font.height()) / 2,
                    text, selected ? gold : render::Color{234, 226, 202, 255}, {0, 0, 0, 255});
    add(bounds, command);
}

void Controls::members(render::Framebuffer& fb, const image::Font& font, int x, int y,
                       int current) {
    for (int i = 0; i < 4; ++i)
        button(fb, font, {x + i * 36, y, 32, 25}, std::to_string(i + 1), {Action::Member, i},
               current == i);
}

void draw_campaign_panel(render::Framebuffer& fb, const image::Font& font,
                         const std::vector<game::TravelRoute>& routes, bool victory,
                         std::int64_t day) {
    constexpr render::Color kGold{244, 210, 137, 255};
    constexpr render::Color kPaper{238, 233, 215, 255};
    constexpr render::Color kShadow{8, 9, 16, 255};
    constexpr int kLeft = 99;
    constexpr int kTop = 107;
    fill_rect(fb, kLeft + 5, kTop + 6, 442, 254, kShadow);
    fill_rect(fb, kLeft, kTop, 442, 254, {19, 30, 46, 255});
    draw_border(fb, kLeft, kTop, 442, 254, kGold);
    draw_border(fb, kLeft + 5, kTop + 5, 432, 244, {107, 94, 73, 255});
    const auto line = [&](int dy, const std::string& text, render::Color color) {
        game::draw_text(fb, font, kLeft + 28, kTop + dy, text, color, kShadow);
    };
    line(22, victory ? "Victory" : "Overland travel", kGold);
    fill_rect(fb, kLeft + 28, kTop + 51, 386, 1, {107, 94, 73, 255});
    if (victory) {
        line(72, "The Hive has fallen.", kPaper);
        line(109, "Your party saved Enroth on day " + std::to_string(day) + ".", kPaper);
        line(151, "Your journal keeps the record of your deeds.", kPaper);
        line(207, "Enter    Continue exploring", kGold);
    } else {
        for (std::size_t i = 0; i < routes.size() && i < 4; ++i) {
            const auto& route = routes[i];
            line(66 + static_cast<int>(i) * 31, std::to_string(i + 1) + "     " + route.destination,
                 kPaper);
            game::draw_text(fb, font, kLeft + 326, kTop + 66 + static_cast<int>(i) * 31,
                            std::to_string(route.days) + " days", kGold, kShadow);
        }
        line(207, "Choose a number to travel.  Esc    Cancel", kGold);
    }
}

// Draw a decoded bitmap straight into the framebuffer, one pixel to one
// pixel. The portraits are 59x79 and belong on the panel at their own size.
void blit(render::Framebuffer& fb, const render::Texture& texture, int left, int top, int rows) {
    if (texture.empty()) {
        return;
    }
    auto pixels = fb.color();
    const auto source = texture.pixels();
    for (int y = 0; y < std::min(rows, static_cast<int>(texture.height())); ++y) {
        const int dy = top + y;
        if (dy < 0 || dy >= fb.height()) {
            continue;
        }
        for (int x = 0; x < static_cast<int>(texture.width()); ++x) {
            const int dx = left + x;
            if (dx < 0 || dx >= fb.width()) {
                continue;
            }
            const auto si =
                (static_cast<std::size_t>(y) * texture.width() + static_cast<std::size_t>(x)) * 4;
            if (source[si + 3] == 0) {
                continue;
            }
            const auto di =
                (static_cast<std::size_t>(dy) * fb.width() + static_cast<std::size_t>(dx)) * 4;
            pixels[di] = source[si];
            pixels[di + 1] = source[si + 1];
            pixels[di + 2] = source[si + 2];
        }
    }
}

// Crop the filled rows from the bottom. All three health images and
// the mana image finish immediately above the same gold cap.
static void blit_gauge(render::Framebuffer& fb, const render::Texture& texture,
                       render::Viewport bar, float rows) {
    if (texture.empty() || rows <= 0)
        return;
    const int height = texture.height();
    const int skip = height - std::clamp(static_cast<int>(rows), 1, std::min(height, bar.height));
    const int left = bar.x;
    const int top = bar.bottom() - height;
    auto pixels = fb.color();
    const auto source = texture.pixels();
    for (int y = skip; y < height; ++y) {
        const int dy = top + y;
        if (dy < 0 || dy >= fb.height()) {
            continue;
        }
        for (int x = 0; x < static_cast<int>(texture.width()); ++x) {
            const int dx = left + x;
            if (dx < 0 || dx >= fb.width()) {
                continue;
            }
            const auto si =
                (static_cast<std::size_t>(y) * texture.width() + static_cast<std::size_t>(x)) * 4;
            const auto di =
                (static_cast<std::size_t>(dy) * fb.width() + static_cast<std::size_t>(dx)) * 4;
            pixels[di] = source[si];
            pixels[di + 1] = source[si + 1];
            pixels[di + 2] = source[si + 2];
        }
    }
}

// The footer overlaps both the portrait frame and the left edge of the side panel.
void draw_frame(render::SceneRenderer& scene, assets::AssetCache& cache) {
    blit(scene.framebuffer(), cache.icon("BORDER3"), 0, 0);
    blit(scene.framebuffer(), cache.icon("BORDER4"), 0, 8);
    blit(scene.framebuffer(), cache.icon("Border1.pcx"), kHudSide.x, kHudSide.y);
    blit(scene.framebuffer(), cache.icon("Border2.pcx"), kHudParty.x, kHudParty.y);
    blit(scene.framebuffer(), cache.icon("FOOTER"), kHudStrip.x, kHudStrip.y);
}

// The schools a member has spells in, in the table's own order.
std::vector<starhaven::data::SpellSchool> schools_known(const game::Character& who) {
    std::vector<starhaven::data::SpellSchool> out;
    for (const int id : who.known_spells) {
        const auto school = static_cast<starhaven::data::SpellSchool>((id - 1) / 11);
        if (std::find(out.begin(), out.end(), school) == out.end()) {
            out.push_back(school);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// The spell book, in the game's own art: the `Book` page fills the
// viewport, the `TAB` school tabs stand on its right edge, and each spell
// wears its `FIRE004`-style icon — the same school-and-number naming the
// projectiles fly by. This install ships no Water icons and only Light's
// emblem, so those spells stand as their names; the grid's spacing is the
// engine's own. `observed` for the names, `inferred` for the layout.
void draw_book(Controls& controls, int member, render::SceneRenderer& scene,
               const image::Font& font, assets::AssetCache& cache, const game::Character& who,
               const data::SpellStatsTable& spells, int school_index, int pick, int readied_id,
               int school_points) {
    auto& fb = scene.framebuffer();
    fill_rect(fb, 0, 0, kWidth, kHeight, {19, 30, 46, 255});
    fill_rect(fb, 8, 8, 460, 344, {219, 203, 177, 255});
    blit(fb, cache.icon("Book"), 8, 8);
    const render::Color ink{54, 32, 12, 255};
    const render::Color paper{238, 224, 190, 255};
    const render::Color gold{244, 210, 137, 255};
    const render::Color shadow{0, 0, 0, 255};
    game::draw_text(fb, font, 480, 22, game::fit_text(font, who.name, 150), gold, shadow);
    game::draw_text(fb, font, 480, 46,
                    std::to_string(who.spell_points) + " / " +
                        std::to_string(who.max_spell_points) + " SP",
                    paper, shadow);
    controls.members(fb, font, 480, 80, member);
    controls.button(fb, font, {478, 315, 152, 30}, "B   Close", {Action::Close});
    const auto schools = schools_known(who);
    if (schools.empty()) {
        game::draw_text(fb, font, 42, 70, "No spells learned", ink, paper);
        game::draw_text(fb, font, 22, 375, "Choose another party member above.", paper, shadow);
        return;
    }
    school_index = std::clamp(school_index, 0, static_cast<int>(schools.size()) - 1);
    const auto school = schools[static_cast<std::size_t>(school_index)];
    constexpr std::array<std::string_view, data::kSpellSchoolCount> kIconPrefix{
        "FIRE", "AIR", "WATER", "EARTH", "SPRT", "MIND", "BODY", "LIGHT", "DARK"};

    // The tabs: one per school with anything written under it.
    for (std::size_t i = 0; i < schools.size(); ++i) {
        const int number = static_cast<int>(schools[i]) + 1;
        const std::string tab =
            "TAB" + std::to_string(number) + (static_cast<int>(i) == school_index ? "B" : "A");
        const int top = 13 + static_cast<int>(i) * 37;
        blit(fb, cache.icon(tab), 426, top);
        controls.add({426, top, 42, 37}, {Action::School, static_cast<int>(i)});
    }

    // The page: the school's emblem, then its spells in a grid.
    const auto prefix = std::string(kIconPrefix[static_cast<std::size_t>(school)]);
    blit(scene.framebuffer(), cache.icon(prefix + "000"), 30, 16);
    game::draw_text(fb, font, 166, 35, std::string(data::school_name(school)) + " Magic", ink,
                    paper);
    game::draw_text(fb, font, 166, 59, "Skill " + std::to_string(school_points), ink, paper);

    std::vector<const data::SpellStatsEntry*> page;
    for (const int id : who.known_spells) {
        const auto* spell = spells.at(id);
        if (spell != nullptr && spell->school == school) {
            page.push_back(spell);
        }
    }
    pick = page.empty() ? 0 : std::clamp(pick, 0, static_cast<int>(page.size()) - 1);
    for (std::size_t i = 0; i < page.size() && i < 12; ++i) {
        const int x = 28 + static_cast<int>(i % 4) * 97;
        const int y = 104 + static_cast<int>(i / 4) * 74;
        const auto& icon = cache.icon(prefix + (page[i]->number < 10 ? "00" : "0") +
                                      std::to_string(page[i]->number));
        blit(fb, icon, x + (94 - icon.width()) / 2, y);
        const auto label = game::fit_text(font, data::cp1252_to_utf8(page[i]->short_name), 92);
        game::draw_text(fb, font, x + (94 - font.text_width(label)) / 2, y + 52, label, ink, paper);
        if (page[i]->id == readied_id)
            draw_border(fb, x - 2, y - 2, 98, 74, {49, 91, 129, 255});
        if (std::cmp_equal(i, pick))
            draw_border(fb, x, y, 94, 70, {151, 94, 26, 255});
        controls.add({x, y, 94, 70}, {Action::Spell, static_cast<int>(i)});
    }
    if (page.empty())
        return;
    const auto& chosen = *page[static_cast<std::size_t>(pick)];
    const int rank = game::rank_of(school_points);
    const std::array costs{chosen.cost_normal, chosen.cost_expert, chosen.cost_master};
    const int cost = costs[static_cast<std::size_t>(std::clamp(rank, 0, 2))];
    game::draw_text(fb, font, 480, 134, "Cost  " + std::to_string(cost) + " SP",
                    cost > who.spell_points ? render::Color{245, 143, 108, 255} : paper, shadow);
    controls.button(fb, font, {478, 270, 152, 32},
                    chosen.id == readied_id ? "Readied" : "Enter   Ready", {Action::Confirm}, true);
    controls.button(fb, font, {478, 210, 74, 28}, "< Prev", {Action::Previous});
    controls.button(fb, font, {556, 210, 74, 28}, "Next >", {Action::Next});
    game::draw_text(fb, font, 20, 362, game::fit_text(font, data::cp1252_to_utf8(chosen.name), 596),
                    gold, shadow);
    int top = 387;
    for (const auto& row : game::wrap_text(font, data::cp1252_to_utf8(chosen.description), 596,
                                           82 / (font.height() + 2))) {
        game::draw_text(fb, font, 20, top, row, paper, shadow);
        top += font.height() + 2;
    }
}

namespace {
// The maps page the globe book opens: outdoors the 128x128 tilemap, each
// cell wearing its own ground art's average colour, indoors the floor
// plan traced from the BLV's upward faces — the cells and floors are the
// maps' own; the projection, the flat-colour reading and the party's
// arrow are the engine's. North is up, the way the wizard's eye draws.
// The eye's dots on the globe, by the ranks the spell's own words grant:
// monsters first, then treasure, then points of interest — here the map's
// event faces stand in for the points. The colours are the engine's.
template <typename ToScreen, typename Put>
void draw_map_eyes(const world::MapSession& session, const game::Battle& battle, int eye_rank,
                   const ToScreen& to_screen, const Put& put) {
    if (eye_rank < 0) {
        return;
    }
    const auto dot = [&](const render::Vec3& at, render::Color colour) {
        int x = 0;
        int y = 0;
        to_screen(at, x, y);
        for (int oy = -1; oy <= 1; ++oy) {
            for (int ox = -1; ox <= 1; ++ox) {
                put(x + ox, y + oy, colour);
            }
        }
    };
    for (std::size_t i = 0; i < session.actors.size(); ++i) {
        if (battle.alive(i)) {
            dot(session.actors[i].position, {200, 60, 50, 255});
        }
    }
    if (eye_rank >= 1) {
        for (const auto& object : session.objects) {
            if (object.item_id > 0) {
                dot(object.position, {220, 200, 80, 255});
            }
        }
    }
    if (eye_rank >= 2) {
        game::visit_event_faces(session, [&](std::uint16_t, std::size_t, render::Vec3 centre) {
            dot(centre, {110, 200, 220, 255});
        });
    }
}

template <typename Put>
void map_line(const Put& put, int x0, int y0, int x1, int y1, render::Color c) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        put(x0, y0, c);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

template <typename Place, typename Put>
void draw_floors(const world::MapSession& session, render::Viewport bounds, const Place& place,
                 const Put& put) {
    for (const auto& f : session.blv.faces) {
        // Up in the file is z: the collision build passes the normal
        // as (nx, nz, ny), so a floor is a face whose nz looks up.
        if (f.invisible() || f.vertex_count < 3 || f.nz() < 0.7f) {
            continue;
        }
        for (std::size_t k = 0; k < f.vertex_count; ++k) {
            const auto& a = session.blv.vertices[f.vertex_ids[k]];
            const auto& b = session.blv.vertices[f.vertex_ids[(k + 1) % f.vertex_count]];
            int x0 = 0;
            int y0 = 0;
            int x1 = 0;
            int y1 = 0;
            place(world::to_render_space(a.x, a.y, a.z), x0, y0);
            place(world::to_render_space(b.x, b.y, b.z), x1, y1);
            if (std::max(x0, x1) < bounds.x || std::min(x0, x1) >= bounds.right() ||
                std::max(y0, y1) < bounds.y || std::min(y0, y1) >= bounds.bottom())
                continue;
            map_line(put, x0, y0, x1, y1, {150, 140, 110, 255});
        }
    }
}

void draw_minimap(render::Framebuffer& fb, assets::AssetCache& cache,
                  const world::MapSession& session, const render::Camera& camera,
                  const game::Battle& battle, int hour, int zoom, int eye_rank) {
    constexpr render::Viewport kMap{kHudMap.x, kHudMap.y + 23, kHudMap.width, 119};
    constexpr int kCenterX = 557;
    constexpr int kCenterY = kHudMap.y + 88;
    const auto pixels = fb.color();
    const auto put = [&](int x, int y, render::Color color) {
        if (!kMap.contains(x, y))
            return;
        const auto i = static_cast<std::size_t>(y * kWidth + x) * 4;
        pixels[i] = color.r;
        pixels[i + 1] = color.g;
        pixels[i + 2] = color.b;
    };
    const float units = std::ldexp(session.outdoor() ? 64.0f : 16.0f, -zoom);
    const auto place = [&](const render::Vec3& at, int& x, int& y) {
        x = kCenterX + static_cast<int>(std::round((at.x - camera.position.x) / units));
        y = kCenterY - static_cast<int>(std::round((at.z - camera.position.z) / units));
    };
    fill_rect(fb, kHudMap.x, kHudMap.y, kHudMap.width, kHudMap.height, {26, 22, 18, 255});
    if (session.outdoor()) {
        const auto& map = cache.icon(session.file_name.substr(0, session.file_name.find('.')));
        constexpr render::TerrainScale kScale{};
        for (int y = kMap.y; y < kMap.bottom(); ++y) {
            const float v =
                kScale.row(camera.position.z - static_cast<float>(y - kCenterY) * units) /
                world::OdmTerrain::kGridDim;
            for (int x = kMap.x; x < kMap.right(); ++x) {
                const float u =
                    kScale.column(camera.position.x + static_cast<float>(x - kCenterX) * units) /
                    world::OdmTerrain::kGridDim;
                if (u >= 0 && u < 1 && v >= 0 && v < 1)
                    put(x, y, map.sample(u, v, render::WrapMode::Clamp));
            }
        }
    } else {
        draw_floors(session, kMap, place, put);
    }
    draw_map_eyes(session, battle, eye_rank, place, put);
    const auto forward = camera.forward();
    const float bearing = std::atan2(forward.x, forward.z) / (2 * render::kPi);
    const int arrow = (9 - static_cast<int>(std::round(bearing * 8))) % 8 + 1;
    blit(fb, cache.icon("MAPDIR" + std::to_string(arrow)), kCenterX - 3, kCenterY - 3);
    // The compass strip repeats every 240 pixels. North is at 209.
    const auto& strip = cache.icon("COMPASS");
    const int center = (209 + static_cast<int>(std::round(bearing * 240)) - 30 + 240) % 240 + 30;
    for (int y = 0; y < 9; ++y) {
        for (int x = 0; x < 38; ++x) {
            const auto c = strip.texel(center - 19 + x, y, render::WrapMode::Clamp);
            fill_rect(fb, 538 + x, kHudMap.y + 10 + y, 1, 1, c);
        }
    }
    const char* frame = hour == 5                ? "TAP3"
                        : hour >= 6 && hour < 20 ? "TAP2"
                        : hour == 20             ? "TAP1"
                                                 : "TAP4";
    blit(fb, cache.icon(frame), kHudMap.x, kHudMap.y);
}

std::string icon_number(int value) {
    return std::to_string(1000 + value).substr(1);
}

// Highlight bitmaps cover just the moving part of each button. Register
// them against the grooves on Border1 and the zoom symbols on TAP.
struct HudButton {
    const char* icon;
    int x;
    int y;
    const char* hint;
};
constexpr std::array kHudArt{
    HudButton{"BUTTBK1", 495, 270, "Quests (Q)"},
    HudButton{"BUTTBK2", 526, 270, "Auto Notes (N)"},
    HudButton{"BUTTBK3", 557, 270, "Map (M)"},
    HudButton{"BUTTBK4", 588, 270, "Calendar"},
    HudButton{"BUTTCAST", 491, 399, "Cast spell (C)"},
    HudButton{"BUTTCAMP", 526, 398, "Rest (R)"},
    HudButton{"BUTTREF", 560, 399, "Quick reference (Z)"},
    HudButton{"BUTTMENU", 594, 399, "Game menu (Esc)"},
    HudButton{"BUTTMINU", 505, 44, "Zoom out"},
    HudButton{"BUTTPLUS", 597, 43, "Zoom in"},
};
static_assert(kHudArt.size() == kHudButtons.size());
}  // namespace

void draw_hud_details(render::Framebuffer& fb, assets::AssetCache& cache, const image::Font& font,
                      const image::Font& numbers, const game::GameSession& live, int zoom,
                      int hovered) {
    const auto& clock = live.clock;
    const auto& hirelings = live.hirelings;
    draw_minimap(fb, cache, live.session, live.camera, live.battle, clock.hour(), zoom,
                 live.map_eye_rank());
    if (live.turn_based) {
        blit(fb, cache.icon("HGLAS" + icon_number((live.hourglass_turn % 10) * 8)), 552,
             kHudMap.y + 1);
    }
    const auto label = [&](const image::Font& face, int center, int mid, int width,
                           std::string_view text) {
        const auto line = game::fit_text(face, text, width);
        game::draw_text(fb, face, center - face.text_width(line) / 2, mid - face.height() / 2, line,
                        {255, 242, 196, 255}, {24, 13, 5, 255});
    };
    for (std::size_t i = 0; i < hirelings.size() && i < 2; ++i) {
        const auto& hire = hirelings[i];
        const auto& roster = live.session.everyone;
        const auto person = std::ranges::find(roster, hire.npc_id, &world::SessionNpc::npc_id);
        if (person != roster.end() && person->picture > 0 && person->picture < 1000)
            blit(fb, cache.icon("NPC" + icon_number(person->picture)), kFollowers[i].x,
                 kFollowers[i].y);
    }
    std::string effects;
    if (live.map_eye_rank() >= 0)
        effects = "Eye";
    if (clock.minutes() < live.torch_until)
        effects += " Light";
    if (live.turn_based)
        effects += " Turn";
    if (!effects.empty())
        label(font, 557, 242, 132, effects);
    for (int i = 0; i < 4; ++i) {
        const auto seat = portrait_bounds(i);
        if (live.party[static_cast<std::size_t>(i)].can_act() && live.party_recovery <= 0)
            blit(fb, cache.icon("BUTTGEM"), seat.x + 56, seat.y - 2);
    }
    label(numbers, 526, 362, 40, std::to_string(live.party_food));
    label(numbers, 579, 362, 60, std::to_string(live.gold));
    if (hovered >= 0 && std::cmp_less(hovered, kHudArt.size())) {
        const auto& art = kHudArt[static_cast<std::size_t>(hovered)];
        blit(fb, cache.icon(art.icon), art.x, art.y);
    }
}

namespace {
std::string hud_hint(const game::GameSession& live, int x, int y) {
    if (live.turn_based && kHudHourglass.contains(x, y))
        return live.party_recovery > 0 ? "Recover for one turn (.)" : "Wait one turn (.)";
    if (const int button = hud_button_at(x, y); button >= 0)
        return kHudArt[static_cast<std::size_t>(button)].hint;
    for (std::size_t i = 0; i < live.party.size(); ++i) {
        const int index = static_cast<int>(i);
        if (portrait_bounds(index).contains(x, y) || gauge_bounds(index, false).contains(x, y) ||
            gauge_bounds(index, true).contains(x, y)) {
            const auto& who = live.party[i];
            return who.name + "   HP " + std::to_string(who.hit_points) + "/" +
                   std::to_string(who.max_hit_points) + "   SP " +
                   std::to_string(who.spell_points) + "/" + std::to_string(who.max_spell_points);
        }
    }
    for (std::size_t i = 0; i < std::min(live.hirelings.size(), kFollowers.size()); ++i) {
        if (kFollowers[i].contains(x, y)) {
            const auto& hire = live.hirelings[i];
            return hire.name + ", " + hire.profession;
        }
    }
    if (render::Viewport{485, 354, 143, 32}.contains(x, y))
        return std::to_string(live.party_food) + " food, " + std::to_string(live.gold) + " gold";
    if (render::Viewport{489, 230, 136, 26}.contains(x, y))
        return std::string(live.clock.weekday()) + ", day " + std::to_string(live.clock.day() + 1) +
               "   " + live.clock.hhmm();
    return {};
}

}  // namespace

void draw_status(render::Framebuffer& fb, const image::Font& font, const game::GameSession& live,
                 int x, int y, std::string_view message) {
    const auto text =
        game::fit_text(font, message.empty() ? hud_hint(live, x, y) : std::string(message), 450);
    if (!text.empty())
        game::draw_text(fb, font, 237 - font.text_width(text) / 2, kHudStrip.y + 2, text,
                        {255, 236, 170, 255}, {0, 0, 0, 255});
}

void draw_map_page(render::SceneRenderer& scene, const world::MapSession& session,
                   const render::Vec3& party, const render::Vec3& forward,
                   std::array<render::Color, 256>& tile_colors, bool& colors_ready, int eye_rank,
                   const game::Battle& battle) {
    auto pixels = scene.framebuffer().color();
    const auto put = [&](int x, int y, render::Color c) {
        if (x < 8 || x >= 468 || y < 8 || y >= 352) {
            return;
        }
        const auto i = (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
        pixels[i] = c.r;
        pixels[i + 1] = c.g;
        pixels[i + 2] = c.b;
    };
    for (int y = 8; y < 352; ++y) {
        for (int x = 8; x < 468; ++x) {
            put(x, y, {26, 22, 18, 255});
        }
    }
    float px = 0.0f;
    float py = 0.0f;
    float heading_x = forward.x;
    float heading_z = forward.z;
    if (session.outdoor()) {
        if (!colors_ready) {
            for (int t = 0; t < 256; ++t) {
                const auto& tex = session.tiles.texture_for(static_cast<std::uint8_t>(t));
                unsigned r = 0, g = 0, b = 0, n = 0;
                const auto source = tex.pixels();
                for (std::size_t i = 0; i + 3 < source.size(); i += 16) {
                    r += source[i];
                    g += source[i + 1];
                    b += source[i + 2];
                    ++n;
                }
                tile_colors[static_cast<std::size_t>(t)] =
                    n > 0 ? render::Color{static_cast<std::uint8_t>(r / n),
                                          static_cast<std::uint8_t>(g / n),
                                          static_cast<std::uint8_t>(b / n), 255}
                          : render::Color{40, 40, 40, 255};
            }
            colors_ready = true;
        }
        constexpr int dim = world::OdmTerrain::kGridDim;
        constexpr int kCell = 2;
        const int left = 8 + (460 - dim * kCell) / 2;
        const int top = 8 + (344 - dim * kCell) / 2;
        for (int gz = 0; gz < dim; ++gz) {
            for (int gx = 0; gx < dim; ++gx) {
                const auto tile = session.terrain.tilemap[static_cast<std::size_t>(gz) * dim + gx];
                const render::Color c = tile_colors[tile];
                const int x = left + gx * kCell;
                const int y = top + gz * kCell;
                for (int oy = 0; oy < kCell; ++oy) {
                    for (int ox = 0; ox < kCell; ++ox) {
                        put(x + ox, y + oy, c);
                    }
                }
            }
        }
        const render::TerrainScale scale{};
        const auto to_screen = [&](const render::Vec3& at, int& sx, int& sy) {
            sx = left + static_cast<int>(scale.column(at.x) * kCell);
            sy = top + static_cast<int>(scale.row(at.z) * kCell);
        };
        draw_map_eyes(session, battle, eye_rank, to_screen, put);
        px = static_cast<float>(left) + scale.column(party.x) * kCell;
        py = static_cast<float>(top) + scale.row(party.z) * kCell;
    } else {
        // The floor plan: every face that looks up, drawn edge by edge.
        float low_x = 1e9f, low_z = 1e9f, high_x = -1e9f, high_z = -1e9f;
        for (const auto& v : session.blv.vertices) {
            const render::Vec3 at = world::to_render_space(v.x, v.y, v.z);
            low_x = std::min(low_x, at.x);
            high_x = std::max(high_x, at.x);
            low_z = std::min(low_z, at.z);
            high_z = std::max(high_z, at.z);
        }
        const float span = std::max({high_x - low_x, high_z - low_z, 1.0f});
        const float fit = 320.0f / span;
        const int left = 8 + 230;
        const int top = 8 + 172;
        const auto place = [&](const render::Vec3& at, int& x, int& y) {
            x = left + static_cast<int>((at.x - (low_x + high_x) * 0.5f) * fit);
            y = top - static_cast<int>((at.z - (low_z + high_z) * 0.5f) * fit);
        };
        draw_floors(session, kWorldView, place, put);
        draw_map_eyes(session, battle, eye_rank, place, put);
        int ix = 0, iy = 0;
        place(party, ix, iy);
        px = static_cast<float>(ix);
        py = static_cast<float>(iy);
    }

    // The party's arrow: a dot and the way it faces.
    const float norm = std::sqrt(heading_x * heading_x + heading_z * heading_z);
    if (norm > 0.001f) {
        heading_x /= norm;
        heading_z /= norm;
    }
    const int ax = static_cast<int>(px);
    const int ay = static_cast<int>(py);
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            put(ax + ox, ay + oy, {235, 60, 40, 255});
        }
    }
    map_line(put, ax, ay, ax + static_cast<int>(heading_x * 9.0f),
             ay - static_cast<int>(heading_z * 9.0f), {235, 60, 40, 255});
}

// The quick reference: the game's own `QUIKREF` frame, whose five columns
// the art measures for us — a label column at x 17..80 and the four
// characters at 86, 180, 274 and 368 — with the party read across at a
// glance. `observed` for the columns, `inferred` for which rows to show.
void draw_quick_reference(render::SceneRenderer& scene, const image::Font& font,
                          assets::AssetCache& cache, const std::array<game::Character, 4>& party,
                          const data::DescriptionTable& stats, int gold, int food) {
    if (font.glyph_count() == 0) {
        return;
    }
    auto pixels = scene.framebuffer().color();
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const auto i = (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
            pixels[i] = static_cast<std::uint8_t>(pixels[i] / 5);
            pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 5);
            pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 5);
        }
    }
    blit(scene.framebuffer(), cache.icon("QUIKREF"), 8, 8);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{175, 175, 175, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    constexpr std::array<int, 4> kColumns{86 + 12, 180 + 12, 274 + 12, 368 + 12};

    game::draw_text(scene.framebuffer(), font, 26, 26, "Quick reference", white, shadow);
    for (std::size_t i = 0; i < party.size(); ++i) {
        game::draw_text(scene.framebuffer(), font, 8 + kColumns[i], 52,
                        game::fit_text(font, party[i].name, 81), white, shadow);
    }
    int y = 72;
    const auto row = [&](const std::string& label, auto value) {
        game::draw_text(scene.framebuffer(), font, 28, y, game::fit_text(font, label, 58), dim,
                        shadow);
        for (std::size_t i = 0; i < party.size(); ++i) {
            game::draw_text(scene.framebuffer(), font, 8 + kColumns[i], y,
                            game::fit_text(font, value(party[i]), 81), white, shadow);
        }
        y += line;
    };
    row("Class", [](const game::Character& who) { return who.class_name; });
    row("Level", [](const game::Character& who) { return std::to_string(who.level); });
    for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
        row(std::string(game::stat_label(stats, a)), [a](const game::Character& who) {
            return std::to_string(who.attribute(static_cast<game::Attribute>(a)));
        });
    }
    row("Hits", [](const game::Character& who) {
        return std::to_string(who.hit_points) + "/" + std::to_string(who.max_hit_points);
    });
    row("Spells", [](const game::Character& who) {
        return std::to_string(who.spell_points) + "/" + std::to_string(who.max_spell_points);
    });
    row("Armour", [](const game::Character& who) { return std::to_string(who.armor_class); });
    row("Skills", [](const game::Character& who) { return std::to_string(who.skills.size()); });
    game::draw_text(scene.framebuffer(), font, 26, 326,
                    std::to_string(gold) + " gold, " + std::to_string(food) +
                        " food     (any key closes)",
                    dim, shadow);
}

namespace {
constexpr render::Color kGold{255, 226, 149, 255};
constexpr render::Color kIvory{255, 248, 225, 255};
constexpr render::Color kShade{0, 0, 0, 255};

void character_frame(Controls& controls, int member, render::SceneRenderer& scene,
                     assets::AssetCache& cache, const game::Character& who,
                     const data::ItemStatsTable& items, int page) {
    auto& fb = scene.framebuffer();
    blit(fb, cache.icon("detbgrnd"), 8, 8);
    draw_doll(scene, cache, items, who);
    constexpr std::array kButtons{"buttsta", "buttski", "buttinv", "buttawa", "buttexi"};
    for (int i = 0; i < 5; ++i) {
        const int x = 20 + i * 93;
        blit(fb,
             cache.icon(std::string(kButtons[static_cast<std::size_t>(i)]) +
                        (page == i ? "2" : "1")),
             x, 315);
        controls.add({x, 315, 64, 32}, i == 4 ? Command{Action::Close} : Command{Action::Page, i});
    }
    for (int i = 0; i < 4; ++i) {
        const auto seat = portrait_bounds(i);
        controls.add(seat, {Action::Member, i});
        if (i == member)
            blit(fb, cache.icon("BUTTyel"), seat.x + 56, seat.y - 2);
    }
}
}  // namespace

// Secondary actions occupy the stone below the resource display.
void draw_panel_action(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                       const image::Font& font, int slot, std::string_view label, Command action) {
    if (slot == 0) {
        const auto& stone = cache.icon("leather");
        blit(fb, stone, 483, 385);
        draw_border(fb, 483, 385, 157, 95, {179, 149, 97, 255});
    }
    const int x = 488 + 74 * (slot % 2);
    const int y = 390 + 28 * (slot / 2);
    const auto text = game::fit_text(font, label, 70);
    game::draw_text(fb, font, x + 36 - font.text_width(text) / 2, y + 4, text, kGold, kShade);
    fill_rect(fb, x + 4, y + 25, 64, 1, {49, 37, 22, 255});
    fill_rect(fb, x + 4, y + 26, 64, 1, {144, 125, 94, 255});
    controls.add({x, y, 73, 27}, action);
}

void draw_sheet(Controls& controls, int member, render::SceneRenderer& scene,
                const image::Font& font, assets::AssetCache& cache, const game::Character& who,
                const data::DescriptionTable& stats, std::int64_t minute,
                const data::JournalTable& awards, const std::set<int>& earned, int page,
                const data::ItemStatsTable& items) {
    if (font.glyph_count() == 0)
        return;
    auto& fb = scene.framebuffer();
    character_frame(controls, member, scene, cache, who, items, page);
    const int line = font.height() + 1;
    const auto text = [&](int x, int y, int width, std::string_view value,
                          render::Color color = kIvory) {
        game::draw_text(fb, font, x, y, game::fit_text(font, value, width), color, kShade);
    };
    const auto field = [&](int x, int y, int width, std::string_view label,
                           const std::string& value) {
        const auto v = game::fit_text(font, value, width / 2);
        const int left = x + width - font.text_width(v);
        text(x, y, left - x - 4, label, kGold);
        text(left, y, width, v);
    };
    blit(fb, cache.icon(page == 0 ? "fr_stats" : page == 1 ? "fr_skill" : "fr_award"), 16, 12);
    text(24, 15, 295, who.name + ",  " + who.class_name, kGold);
    text(325, 15, 128,
         page == 1   ? std::to_string(who.skill_points) + " points"
         : page == 3 ? "Awards"
                     : "Level " + std::to_string(who.level),
         kGold);
    if (page == 0) {
        for (std::size_t i = 0; i < game::kAttributeCount; ++i) {
            const auto v = who.attribute(static_cast<game::Attribute>(i));
            field(26, 51 + 18 * static_cast<int>(i), 214, game::stat_label(stats, i),
                  std::to_string(v) + " / " + std::to_string(who.attributes[i]));
        }
        field(26, 195, 214, game::stat_label(stats, 7),
              std::to_string(who.hit_points) + " / " + std::to_string(who.max_hit_points));
        field(26, 213, 214, game::stat_label(stats, 9),
              std::to_string(who.spell_points) + " / " + std::to_string(who.max_spell_points));
        field(26, 231, 214, game::stat_label(stats, 8), std::to_string(who.armor_class));
        std::string condition = "Good";
        if (!who.affliction.empty())
            condition = who.affliction;
        else if (who.hit_points <= 0)
            condition = "Unconscious";
        else if (who.poisoned > 0)
            condition = "Poisoned";
        else if (who.diseased > 0)
            condition = "Diseased";
        field(26, 265, 214, game::stat_label(stats, 10), condition);
        field(26, 283, 214, "Skill points", std::to_string(who.skill_points));
        field(272, 50, 177, game::stat_label(stats, 12), std::to_string(who.age));
        field(272, 68, 177, game::stat_label(stats, 13), std::to_string(who.level));
        field(272, 86, 177, game::stat_label(stats, 14), std::to_string(who.experience));
        text(272, 125, 177, "Equipment", kGold);
        int y = 144;
        for (int id : who.equipped) {
            if (id <= 0 || y + font.height() > 197)
                continue;
            if (const auto* item = items.at(static_cast<std::size_t>(id))) {
                text(272, y, 177, data::cp1252_to_utf8(item->name));
                y += line;
            }
        }
        if (y == 144)
            text(272, y, 177, "Unarmed");
        controls.add({264, 120, 193, 78}, {Action::Page, 2});
        constexpr std::array names{"Fire", "Electricity", "Cold", "Poison", "Magic"};
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto r = i == 4 ? static_cast<std::size_t>(data::Resistance::Magic) : i;
            field(272, 212 + 18 * static_cast<int>(i), 177, names[i],
                  std::to_string(who.resistances[r] + who.gear_resistances[r] +
                                 who.temp_resistances[r]));
        }
        std::string active;
        const auto note = [&](const char* name, bool enabled) {
            if (enabled)
                active += (active.empty() ? std::string{} : "   ") + name;
        };
        note("Haste", who.haste_until > minute);
        note("Bless", who.bless_until > minute);
        note("Heroism", who.heroism_until > minute);
        note("Stone Skin", who.stone_skin_until > minute);
        note("Armor +", who.temp_armor > 0);
        text(20, 354, 440, active.empty() ? "Statistics" : active, kGold);
    } else if (page == 1) {
        const int rows = std::max(1, 252 / line);
        int i = 0;
        for (const auto& [skill, packed] : who.skills) {
            if (i >= 2 * rows)
                break;
            const int x = 24 + (i / rows) * 222, y = 49 + (i % rows) * line;
            const int points = game::skill_points(packed);
            const auto label = (i < 5 ? std::to_string(i + 5) + "  " : "") + skill;
            const auto rank = game::skill_rank(packed);
            text(x, y, 124, label, who.skill_points >= game::raise_cost(points) ? kGold : kIvory);
            text(x + 126, y, 76,
                 (rank > 0 ? std::string(game::kRankNames[static_cast<std::size_t>(rank)]) + " "
                           : "") +
                     std::to_string(points));
            controls.add({x, y, 204, line}, {Action::RaiseSkill, i++});
        }
        text(20, 354, 440, "Click a skill to spend its next level in points", kGold);
    } else {
        int y = 49;
        for (const auto& row : awards.entries()) {
            if (!earned.contains(row.bit) || !row.has_text())
                continue;
            for (const auto& part :
                 game::wrap_text(font, data::cp1252_to_utf8(row.text), 393, (305 - y) / line)) {
                text(26, y, 393, part);
                y += line;
            }
        }
        if (y == 49)
            text(26, y, 393, "No awards yet");
        text(20, 354, 440, "Party awards", kGold);
    }
}

void draw_party_strip(render::SceneRenderer& scene, assets::AssetCache& cache,
                      const std::array<game::Character, 4>& party,
                      const std::array<bool, 4>& wincing) {
    for (std::size_t i = 0; i < party.size(); ++i) {
        const auto& who = party[i];
        const auto seat = portrait_bounds(static_cast<int>(i));
        const int left = seat.x;
        const int frame = game::portrait_frame_of(who, wincing[i]);
        blit(scene.framebuffer(), cache.icon(game::portrait_entry(who.face, frame)), left, seat.y);
        if (who.max_hit_points > 0) {
            const float hits = std::clamp(static_cast<float>(who.hit_points) /
                                              static_cast<float>(who.max_hit_points),
                                          0.0f, 1.0f);
            const auto bar = gauge_bounds(static_cast<int>(i), false);
            const auto& art = cache.icon(hits > 0.5f    ? "HITSFULL"
                                         : hits > 0.25f ? "HITSHALF"
                                                        : "HITSQTR");
            // The three pieces cover 38, 21 and 19 rows respectively.
            const float rows = hits > 0.5f    ? 40 + (hits - 0.5f) * 76
                               : hits > 0.25f ? 19 + (hits - 0.25f) * 84
                                              : hits * 76;
            blit_gauge(scene.framebuffer(), art, bar, rows);
        }
        if (who.max_spell_points > 0) {
            const float mana = std::clamp(static_cast<float>(who.spell_points) /
                                              static_cast<float>(who.max_spell_points),
                                          0.0f, 1.0f);
            const auto bar = gauge_bounds(static_cast<int>(i), true);
            blit_gauge(scene.framebuffer(), cache.icon("MANAFULL"), bar,
                       mana * static_cast<float>(bar.height));
        }
    }
}

// Shaping the party before the world starts, in the game's own hall:
// `Makeme.pcx` is the whole screen — four marble columns, each with an
// oval seat, a name plate and a green slab — under the `MAKETOP` band.
// The seats sit at x 17, 176, 334 and 493, measured from the art. The
// twelve portraits, the six base classes and the names are the game's
// own. The point counter is shared across all four seats.
void draw_creation(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const game::PartyDraft& draft, int slot, int stat,
                   const data::DescriptionTable& stats, std::string_view message, bool editing) {
    if (font.glyph_count() == 0)
        return;
    auto& fb = scene.framebuffer();
    blit(fb, cache.icon("MAKESKY"), 0, 0);
    blit(fb, cache.icon("MAKETOP"), 0, 0);
    blit(fb, cache.icon("Makeme.pcx"), 0, 23);
    constexpr render::Color kWhite{240, 237, 221, 255};
    constexpr render::Color kDim{193, 196, 185, 255};
    constexpr render::Color kMark{255, 220, 106, 255};
    constexpr render::Color kShadow{0, 0, 0, 255};
    constexpr render::Color kGreen{148, 239, 160, 255};
    const auto label = [&](int x, int y, int width, std::string_view text, render::Color color) {
        game::draw_text(fb, font, x, y, game::fit_text(font, text, width), color, kShadow);
    };
    constexpr std::array<int, 4> kSeats{17, 176, 334, 493};
    for (int i = 0; i < 4; ++i) {
        const auto& who = draft.members[static_cast<std::size_t>(i)];
        const int x = kSeats[static_cast<std::size_t>(i)];
        const bool selected = i == slot;
        controls.add({x - 8, 25, 148, 362}, {Action::Member, i});
        controls.add({x + 68, 30, 31, 20}, {Action::PreviousFace, i});
        controls.add({x + 100, 30, 32, 20}, {Action::Face, i});
        controls.add({x - 7, 122, 145, 22}, {Action::EditName, i});
        if (selected)
            draw_border(fb, x - 8, 25, 148, 362, kMark);
        blit(fb, cache.icon(game::portrait_entry(who.face)), x, 35);
        label(x + 70, 59, 65, "HP " + std::to_string(who.max_hit_points), kWhite);
        label(x + 70, 81, 65, "SP " + std::to_string(who.max_spell_points), kWhite);
        label(x - 3, 124, 138, who.name + (editing && selected ? "_" : ""),
              selected ? kMark : kWhite);
        label(x - 3, 149, 138, who.class_name, selected ? kMark : kWhite);
        for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
            const int y = 169 + static_cast<int>(a) * 17;
            const bool focus = selected && std::cmp_equal(stat, a);
            if (focus)
                fill_rect(fb, x - 4, y, 136, 17, {59, 64, 36, 255});
            label(x - 2, y, 103, game::stat_label(stats, a), focus ? kMark : kDim);
            label(x + 103, y, 30, std::to_string(who.attributes[a]), focus ? kMark : kWhite);
            controls.add({x - 6, y, 142, 17}, {Action::Attribute, i * 10 + static_cast<int>(a)});
        }
        int y = 293;
        for (const auto access : {game::SkillAccess::Granted, game::SkillAccess::Offered}) {
            for (const auto& [name, rank] : who.skills) {
                const int id = game::skill_id(name);
                if (game::class_skill_access(game::class_id(who.class_name), id) != access)
                    continue;
                label(x - 2, y, 138, name, access == game::SkillAccess::Granted ? kDim : kGreen);
                controls.add({x - 6, y, 142, 19}, {Action::ChooseSkill, i * 100 + id});
                y += 19;
            }
        }
        while (y < 369) {
            label(x - 2, y, 138, "Choose skill", kMark);
            y += 19;
        }
    }
    const auto& who = draft.members[static_cast<std::size_t>(slot)];
    fill_rect(fb, 40, 396, 432, 76, {10, 29, 25, 255});
    fill_rect(fb, 198, 397, 1, 74, {123, 111, 85, 255});
    for (int i = 0; i < 6; ++i) {
        const int x = 42 + (i % 2) * 78;
        const int y = 399 + (i / 2) * 24;
        const auto name = game::kBaseClasses[static_cast<std::size_t>(i)];
        label(x, y, 77, name, name == who.class_name ? kMark : kWhite);
        controls.add({x, y, 78, 23}, {Action::ChooseClass, i});
    }
    int n = 0;
    for (int id = 0; id < game::kSkillSlots; ++id) {
        if (game::class_skill_access(game::class_id(who.class_name), id) !=
            game::SkillAccess::Offered)
            continue;
        const int x = 203 + (n % 3) * 90;
        const int y = 399 + (n / 3) * 24;
        const std::string name(game::kSkillNames[static_cast<std::size_t>(id)]);
        label(x, y, 88, name, who.skills.contains(name) ? kGreen : kWhite);
        controls.add({x, y, 89, 23}, {Action::ChooseSkill, slot * 100 + id});
        ++n;
    }
    const auto points = std::to_string(draft.remaining());
    label(543 - font.text_width(points) / 2, 401, 42, points, kMark);
    controls.add({482, 395, 20, 32}, {Action::Adjust, -1});
    controls.add({584, 395, 19, 32}, {Action::Adjust, 1});
    controls.add({482, 429, 121, 43}, {Action::Confirm});
    controls.button(fb, font, {15, 1, 80, 22}, "R Reset", {Action::Key, 'r'});
    controls.button(fb, font, {98, 1, 92, 22}, "P Preset", {Action::Key, 'p'});
    fill_rect(fb, 193, 1, 431, 21, {21, 36, 37, 255});
    label(199, 2, 420, message.empty() ? "Select a stat, use -/+   Right-click for help" : message,
          kMark);
}

// The loading screen: the game's own `loading.pcx` picture, a progress
// rectangle and the name of the step under way. The original's two loading
// modes and their exact progress updates are `unknown` (see
// docs/explanation/startup-journey.md), so the picture-and-rectangle
// composition is this engine's.
void draw_loading(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                  const game::LoadingPlan& plan) {
    auto pixels = scene.framebuffer().color();
    std::fill(pixels.begin(), pixels.end(), 0);
    blit(scene.framebuffer(), cache.icon("loading.pcx"), 0, 0);

    constexpr int kBarX = 170;
    constexpr int kBarY = 428;
    constexpr int kBarWidth = 300;
    constexpr int kBarHeight = 18;
    const render::Color edge{232, 226, 200, 255};
    draw_border(scene.framebuffer(), kBarX - 2, kBarY - 2, kBarWidth + 4, kBarHeight + 4, edge);
    const int filled = static_cast<int>(plan.progress() * static_cast<float>(kBarWidth));
    fill_rect(scene.framebuffer(), kBarX, kBarY, filled, kBarHeight, edge);

    if (font.glyph_count() == 0 || !plan.active()) {
        return;
    }
    const render::Color white{232, 232, 226, 255};
    const render::Color shadow{0, 0, 0, 255};
    std::string what{game::LoadingPlan::phase_name(plan.phase())};
    if (plan.kind() == game::LoadRequestKind::SavedSlot) {
        what = "Slot " + std::to_string(plan.slot()) + " - " + what;
    }
    game::draw_text(scene.framebuffer(), font, kBarX, kBarY - font.height() - 6, what, white,
                    shadow);
}

// The journal: what the held quest bits say, in Quests.txt's own words,
// and the honors under them. The walker has kept this state all along;
// this is the first page it is written on.
void draw_journal(render::SceneRenderer& scene, const image::Font& font,
                  const data::JournalTable& quests, const data::JournalTable& awards,
                  const std::set<int>& bits, const std::set<int>& earned,
                  const data::JournalTable& notes, const std::set<int>& collected,
                  const std::set<int>& resolved_quests, int page) {
    if (font.glyph_count() == 0) {
        return;
    }
    auto pixels = scene.framebuffer().color();
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const auto i = (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
            pixels[i] = static_cast<std::uint8_t>(pixels[i] / 6);
            pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 6);
            pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 6);
        }
    }
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{170, 170, 170, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 10;
    game::draw_text(scene.framebuffer(), font, 24, y,
                    page == 0 ? "Journal  (left/right: the chronicle)"
                              : "Chronicle  (left/right: the journal)",
                    white, shadow);
    y += line * 2;

    const auto wrap = [&](const std::string& text, const render::Color& colour) {
        std::string word;
        int x = 24;
        for (std::size_t i = 0; i <= text.size(); ++i) {
            const char ch = i < text.size() ? text[i] : ' ';
            if (ch != ' ' && ch != '\n') {
                word += ch;
                continue;
            }
            const int width = font.text_width(word + " ");
            if (x + width > kWidth - 24) {
                x = 24;
                y += line;
            }
            if (y < kHeight - line * 2 - 8) {
                game::draw_text(scene.framebuffer(), font, x, y, word, colour, shadow);
            }
            x += width;
            word.clear();
        }
        y += line;
    };

    if (page == 0) {
        // The campaign's own yardstick: the frozen contract measured live.
        const auto report =
            game::audit_completion(game::completion_manifest(), resolved_quests, earned, collected);
        game::draw_text(scene.framebuffer(), font, 24, kHeight - line - 8,
                        std::string("Quests ") + std::to_string(report.quests.done) + " of " +
                            std::to_string(report.quests.total) + ", awards " +
                            std::to_string(report.awards.done) + " of " +
                            std::to_string(report.awards.total) + ", chronicle " +
                            std::to_string(report.autonotes.done) + " of " +
                            std::to_string(report.autonotes.total) + " - " +
                            std::to_string(report.percent()) + "% complete",
                        dim, shadow);
    }
    if (page == 1) {
        // The obelisk grid first: the fifteen fragments are columns, and
        // side by side they spell the sentence. A missing stone leaves
        // its column dark.
        bool any_stone = false;
        std::array<std::string, 15> columns{};
        for (int c = 0; c < 15; ++c) {
            const int note = 79 + c;
            if (!collected.contains(note)) {
                continue;
            }
            for (const auto& row : notes.entries()) {
                if (row.bit != note || !row.has_text()) {
                    continue;
                }
                std::string text = data::cp1252_to_utf8(row.text);
                if (const auto colon = text.find(':'); colon != std::string::npos) {
                    text = text.substr(colon + 1);
                }
                std::string cleaned;
                for (const char ch : text) {
                    if (ch == '_') {
                        cleaned += ' ';
                    } else if (ch != ' ' || !cleaned.empty()) {
                        cleaned += ch == '"' ? ' ' : ch;
                    }
                }
                while (!cleaned.empty() && cleaned.front() == ' ') {
                    cleaned.erase(cleaned.begin());
                }
                columns[static_cast<std::size_t>(c)] = cleaned;
                any_stone = true;
            }
        }
        if (any_stone) {
            std::size_t depth = 0;
            for (const auto& column : columns) {
                depth = std::max(depth, column.size());
            }
            game::draw_text(scene.framebuffer(), font, 24, y, "The obelisks:", white, shadow);
            y += line;
            for (std::size_t r = 0; r < depth && y < kHeight - line * 3; ++r) {
                std::string across;
                for (const auto& column : columns) {
                    across += column.empty() ? '?' : r < column.size() ? column[r] : ' ';
                }
                game::draw_text(scene.framebuffer(), font, 24, y, across, white, shadow);
                y += line - 2;
            }
            y += line;
        }
        // The chronicle: what the events wrote as the story advanced,
        // worded by Autonotes.txt itself, newest stages last.
        std::size_t written = 0;
        for (const auto& row : notes.entries()) {
            if (!collected.contains(row.bit) || !row.has_text() ||
                (row.bit >= 79 && row.bit <= 93)) {
                continue;
            }
            ++written;
            wrap("\x95 " + data::cp1252_to_utf8(row.text), white);
            y += 2;
            if (y >= kHeight - line * 3) {
                game::draw_text(scene.framebuffer(), font, 24, y, "...", dim, shadow);
                break;
            }
        }
        if (written == 0) {
            wrap("Nothing written yet.", dim);
        }
        return;
    }
    std::size_t noted = 0;
    for (const auto& row : quests.entries()) {
        if (!bits.contains(row.bit) || !row.has_text()) {
            continue;
        }
        ++noted;
        wrap("\x95 " + data::cp1252_to_utf8(row.text), white);
        y += 2;
        if (y >= kHeight - line * 3) {
            game::draw_text(scene.framebuffer(), font, 24, y, "...", dim, shadow);
            break;
        }
    }
    if (noted == 0) {
        game::draw_text(scene.framebuffer(), font, 24, y, "Nothing is asked of the party yet.", dim,
                        shadow);
        y += line * 2;
    }
    if (!earned.empty() && y < kHeight - line * 4) {
        y += line;
        game::draw_text(scene.framebuffer(), font, 24, y, "Honors", white, shadow);
        y += line;
        for (const auto& row : awards.entries()) {
            if (!earned.contains(row.bit) || !row.has_text() || y >= kHeight - line * 2 - 8) {
                continue;
            }
            game::draw_text(scene.framebuffer(), font, 32, y, data::cp1252_to_utf8(row.text), dim,
                            shadow);
            y += line;
        }
    }
    game::draw_text(scene.framebuffer(), font, 24, kHeight - line - 8, "J closes", dim, shadow);
}

// One character's pack, on the grid, with the item art the game draws.
// The paperdoll, shared by the pack screen and the sheet's inventory page.
void draw_doll(render::SceneRenderer& scene, assets::AssetCache& cache,
               const data::ItemStatsTable& items, const game::Character& who) {
    // The paperdoll: the panel, then the body whose letter is the face's —
    // the twelve dolls and the twelve portraits share their eight-male,
    // four-female lettering. An item's Equip X/Y is a point on the 640x480
    // screen, and the items themselves place the body: all seven boots'
    // art bottoms out at screen row 350, the body is 298 tall, and the helms
    // centre on column 561 — so the body stands at (504, 52), its feet on
    // the panel's bottom edge with the panel flush in the corner. `observed`
    // — see docs/formats/paperdoll.md.
    constexpr int kDollLeft = kWidth - 173;
    constexpr int kDollTop = 0;
    constexpr int kBodyLeft = 504;
    constexpr int kBodyTop = 52;
    blit(scene.framebuffer(), cache.icon("BACKDOLL"), kDollLeft, kDollTop);

    // What is worn, by its equip type: a cloak's larger half hangs behind
    // the body, body armor swaps the torso for its own overlay, and
    // everything else is the item's art at its recorded point.
    const auto worn = [&](data::ItemEquipType type) -> const data::ItemStatsEntry* {
        for (const int id : who.equipped) {
            if (id <= 0) {
                continue;
            }
            const auto* row = items.at(static_cast<std::size_t>(id));
            if (row != nullptr && row->equip_type == type) {
                return row;
            }
        }
        return nullptr;
    };
    if (const auto* cloak = worn(data::ItemEquipType::Cloak);
        cloak != nullptr && !cloak->picture.empty() && cloak->picture.back() == 'a') {
        std::string back = cloak->picture;
        back.back() = 'b';
        blit(scene.framebuffer(), cache.icon(back), kBodyLeft - 15, kBodyTop + 60);
    }

    const bool female = game::face_is_female(who.face);
    std::string body = female ? "grl" : "ml";
    body += static_cast<char>('a' + who.face - (female ? game::kMaleFaceCount : 0));
    blit(scene.framebuffer(), cache.icon(body + "bod"), kBodyLeft, kBodyTop);

    const auto* armor = worn(data::ItemEquipType::Armor);
    std::string arm = body;
    if (armor != nullptr && armor->picture.size() > 4) {
        // "chn1icon" wears as "chn1bod", centred on the body with its top at
        // the shoulder line. The rule is calibrated by eye. `inferred`
        const std::string stem = armor->picture.substr(0, armor->picture.size() - 4);
        if (!cache.icon(stem + "arm1").empty())
            arm = stem;
        const render::Texture& torso = cache.icon(stem + "bod");
        blit(scene.framebuffer(), torso, kBodyLeft + (114 - static_cast<int>(torso.width())) / 2,
             kBodyTop + 60);
    }

    // The base body ends at the far shoulder. A two-handed grip reaches
    // across the torso, the free arm hangs just inside the panel.
    const bool across = worn(data::ItemEquipType::TwoHandedWeapon) != nullptr;
    const auto& sleeve = cache.icon(arm + (across ? "arm2" : "arm1"));
    const int arm_x = across ? kBodyLeft + 18 : 631 - static_cast<int>(sleeve.width());
    blit(scene.framebuffer(), sleeve, arm_x, kBodyTop + 50);
    for (const int id : who.equipped) {
        if (id <= 0) {
            continue;
        }
        const auto* row = items.at(static_cast<std::size_t>(id));
        if (row != nullptr && (row->equip_x != 0 || row->equip_y != 0)) {
            blit(scene.framebuffer(), cache.icon(row->picture), row->equip_x, row->equip_y);
        }
    }
}

void draw_pack(Controls& controls, int member, render::SceneRenderer& scene,
               const image::Font& font, assets::AssetCache& cache, const game::Character& who,
               const game::Pack& pack,  // NOLINT
               const data::ItemStatsTable& items, const data::StandardBonusTable& standard,
               const data::SpecialBonusTable& special, bool worn, bool trading, int cursor_x,
               int cursor_y, int sale_offer) {
    if (font.glyph_count() == 0) {
        return;
    }
    auto& fb = scene.framebuffer();
    const render::Color gold{244, 210, 137, 255};
    const render::Color dim{189, 197, 202, 255};
    const render::Color shadow{0, 0, 0, 255};
    const render::Color rule{107, 94, 73, 255};
    constexpr int kLeft = 14;
    constexpr int kTop = 13;
    constexpr int kGridWidth = game::kPackWidth * game::kCellSize;
    constexpr int kGridHeight = game::kPackHeight * game::kCellSize;
    static_assert(kLeft + kGridWidth < 467);
    if (trading) {
        blit(fb, cache.icon("leather"), 8, 8);
        draw_doll(scene, cache, items, who);
        for (int i = 0; i < 4; ++i)
            controls.add(portrait_bounds(i), {Action::Member, i});
        game::draw_text(fb, font, 23, 321, who.name + "   /   Return to counter", gold, shadow);
        blit(fb, cache.icon("buttexi1"), 392, 315);
        controls.add({16, 309, 442, 41}, {Action::Close});
    } else {
        character_frame(controls, member, scene, cache, who, items, 2);
    }
    controls.add({467, 0, 173, 353}, {Action::Worn});
    if (worn) {
        blit(fb, cache.icon("fr_skill"), 16, 12);
        game::draw_text(fb, font, 27, 15, who.name + "  /  Equipment", gold, shadow);
        for (std::size_t i = 0; i < game::kSlotCount; ++i) {
            const int x = i < 5 ? 26 : 248, y = 54 + static_cast<int>(i % 5) * 50;
            game::draw_text(fb, font, x, y, game::slot_name(static_cast<game::Slot>(i)), gold,
                            shadow);
            const auto* item =
                who.equipped[i] > 0 ? items.at(static_cast<std::size_t>(who.equipped[i])) : nullptr;
            const auto name = item ? data::cp1252_to_utf8(item->name) +
                                         (who.equipped_broken[i] ? " (broken)" : "")
                                   : "-";
            game::draw_text(fb, font, x, y + 19, game::fit_text(font, name, 198), kIvory, shadow);
            if (item)
                controls.add({x, y, 199, 43}, {Action::Remove, static_cast<int>(i)});
        }
        game::draw_text(fb, font, 20, 354, "Click a worn item to return it to the pack", gold,
                        shadow);
        draw_panel_action(controls, fb, cache, font, 0, "Pack", {Action::Worn});
        draw_panel_action(controls, fb, cache, font, 1, "Close", {Action::Close});
        return;
    }
    draw_panel_action(controls, fb, cache, font, 0, "Equip", {Action::Key, 'e'});
    draw_panel_action(controls, fb, cache, font, 1, "Use", {Action::Key, 'u'});
    draw_panel_action(controls, fb, cache, font, 2, "Mix", {Action::Key, 'm'});
    draw_panel_action(controls, fb, cache, font, 3, "Worn", {Action::Worn});
    if (sale_offer >= 0)
        draw_panel_action(controls, fb, cache, font, 4, "Sell", {Action::Key, 's'});
    fill_rect(fb, kLeft, kTop, kGridWidth, kGridHeight, {12, 21, 32, 255});
    const auto& grid = cache.icon("fr_inven");
    if (!grid.empty()) {
        blit(fb, grid, kLeft, kTop);
    } else {
        for (int y = 0; y <= kGridHeight; y += game::kCellSize)
            fill_rect(fb, kLeft, kTop + y, kGridWidth + 1, 1, rule);
        for (int x = 0; x <= kGridWidth; x += game::kCellSize)
            fill_rect(fb, kLeft + x, kTop, 1, kGridHeight + 1, rule);
    }
    for (int y = 0; y < game::kPackHeight; ++y)
        for (int x = 0; x < game::kPackWidth; ++x)
            controls.add(
                {
                    kLeft + x * game::kCellSize,
                    kTop + y * game::kCellSize,
                    game::kCellSize,
                    game::kCellSize,
                },
                {Action::Cell, y * game::kPackWidth + x});

    for (const auto& carried : pack.items()) {
        const auto* row = items.at(static_cast<std::size_t>(carried.item_id));
        if (row == nullptr) {
            continue;
        }
        blit(scene.framebuffer(), cache.icon(row->picture), kLeft + carried.x * game::kCellSize,
             kTop + carried.y * game::kCellSize);
    }

    // The cursor: a bright cell border, and what the thing under it is —
    // with what a counter would pay, when one is open.
    if (cursor_x >= 0 && cursor_y >= 0) {
        const int px = kLeft + cursor_x * game::kCellSize;
        const int py = kTop + cursor_y * game::kCellSize;
        draw_border(fb, px, py, game::kCellSize + 1, game::kCellSize + 1, gold);
        const auto* under = pack.at(cursor_x, cursor_y);
        const auto* row =
            under != nullptr ? items.at(static_cast<std::size_t>(under->item_id)) : nullptr;
        if (row != nullptr) {
            draw_border(fb, kLeft + under->x * game::kCellSize, kTop + under->y * game::kCellSize,
                        under->width * game::kCellSize + 1, under->height * game::kCellSize + 1,
                        gold);
            const bool known = under->identified || row->unidentified_name.empty();
            const auto label =
                known ? data::cp1252_to_utf8(game::enchanted_name(
                            row->name, standard.at(static_cast<std::size_t>(under->standard_bonus)),
                            special.at(static_cast<std::size_t>(under->special_bonus))))
                      : data::cp1252_to_utf8(row->unidentified_name) + " (unidentified)";
            const auto price = sale_offer >= 0 ? "Sell for " + std::to_string(sale_offer) + " gold"
                               : known         ? std::to_string(row->value) + " gold"
                                               : std::string{};
            game::draw_text(fb, font, 18, 354,
                            game::fit_text(font, label, 432 - font.text_width(price)), gold,
                            shadow);
            game::draw_text(fb, font, 453 - font.text_width(price), 354, price, kIvory, shadow);
        } else {
            game::draw_text(fb, font, 18, 354,
                            who.name + "   /   " + std::to_string(pack.size()) + " items", dim,
                            shadow);
        }
    }
}

// The game's own interface font. A missing font is not fatal: the world still
// renders, without the overlay.
image::Font load_font(const std::filesystem::path& data_dir, const char* name) {
    lod::LodArchive icons;
    image::Font font;
    std::span<const std::byte> raw;
    if (lod::LodArchive::open(data_dir / "icons.lod", icons) == lod::LodError::None &&
        icons.payload(name, raw) == lod::LodArchive::PayloadError::None) {
        (void)image::Font::parse(raw, font);
    }
    return font;
}

// Name the things standing in the world, using the game's own font. A label is
// drawn centred over its subject and only when the subject is in front of the
// camera and near enough to read.
void draw_labels(render::SceneRenderer& scene, const world::MapSession& session,
                 const image::Font& font, const render::Vec3& eye) {
    if (font.glyph_count() == 0) {
        return;
    }
    // Beyond this the text is unreadable clutter rather than information.
    constexpr float kRange = 4096.0f;
    constexpr float kLift = 200.0f;  // roughly a body height above the feet
    // A billboard writes its own depth, and a sprite's centre sits marginally
    // nearer than the point it is anchored at. This tolerance keeps a thing
    // from occluding itself.
    constexpr float kDepthSlack = 0.0005f;

    auto label = [&](const std::string& text, const render::Vec3& at, render::Color colour) {
        if (text.empty()) {
            return;
        }
        const render::Vec3 d{at.x - eye.x, at.y - eye.y, at.z - eye.z};
        if (d.x * d.x + d.y * d.y + d.z * d.z > kRange * kRange) {
            return;
        }
        render::ScreenVertex p;
        if (!scene.project_point({at.x, at.y + kLift, at.z}, p) || !scene.on_screen(p)) {
            return;
        }
        // The subject itself is drawn as a billboard, so the depth already at
        // its pixel is the subject's own unless a wall is in front. Comparing
        // against the point being labelled — not the raised label position —
        // keeps a monster's own sprite from hiding its name.
        render::ScreenVertex feet;
        if (scene.project_point(at, feet) &&
            scene.framebuffer().depth_at(static_cast<int>(feet.x), static_cast<int>(feet.y)) <
                feet.z - kDepthSlack) {
            return;
        }
        const auto view = scene.viewport();
        const int width = font.text_width(text);
        if (width > view.width || static_cast<int>(p.y) + font.height() > view.bottom())
            return;
        const int x = std::clamp(static_cast<int>(p.x) - width / 2, view.x, view.right() - width);
        game::draw_text(scene.framebuffer(), font, x, static_cast<int>(p.y), text, colour,
                        render::Color{0, 0, 0, 255});
    };

    for (const auto& a : session.actors) {
        label(a.name, a.position, render::Color{255, 200, 200, 255});
    }
    for (const auto& o : session.objects) {
        label(o.name, o.position, render::Color{200, 230, 255, 255});
    }
}

// A panel in the corner naming what the player is looking at, with a dark
// backing so the text reads against any world behind it.
void draw_panel(render::SceneRenderer& scene, const image::Font& font,
                const game::Inspected& what) {
    if (what.empty() || font.glyph_count() == 0) {
        return;
    }
    const int line_height = font.height() + 2;
    int widest = font.text_width(what.title);
    for (const auto& line : what.lines) {
        widest = std::max(widest, font.text_width(line));
    }

    constexpr int kPad = 6;
    const int rows = 1 + static_cast<int>(what.lines.size());
    const auto view = scene.viewport();
    const int box_w = std::min(widest + kPad * 2, view.width - 8);
    const int box_h = rows * line_height + kPad * 2;
    const int x0 = view.right() - box_w - 4;
    const int y0 = view.bottom() - box_h - 4;

    auto pixels = scene.framebuffer().color();
    for (int y = y0; y < y0 + box_h; ++y) {
        for (int x = x0; x < x0 + box_w; ++x) {
            if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) {
                continue;
            }
            const auto i = (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
            // Darken rather than overwrite, so the panel sits in the scene.
            pixels[i] = static_cast<std::uint8_t>(pixels[i] / 4);
            pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 4);
            pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 4);
        }
    }

    int y = y0 + kPad;
    game::draw_text(scene.framebuffer(), font, x0 + kPad, y,
                    game::fit_text(font, what.title, box_w - 2 * kPad),
                    render::Color{255, 236, 170, 255}, render::Color{0, 0, 0, 255});
    y += line_height;
    for (const auto& line : what.lines) {
        game::draw_text(scene.framebuffer(), font, x0 + kPad, y,
                        game::fit_text(font, line, box_w - 2 * kPad),
                        render::Color{220, 220, 220, 255}, render::Color{0, 0, 0, 255});
        y += line_height;
    }
}

// A directory of the establishments the design table places on this map,
// drawn down the left edge. They have no position in the world, so a list is
// the honest way to show them.
void draw_directory(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                    const world::MapSession& session, const game::GameClock& clock,
                    const data::ProfessionTextTable& trade_talk,
                    const std::vector<const data::BuildingStatsEntry*>& shops, int page) {
    if (font.glyph_count() == 0) {
        return;
    }
    auto& fb = scene.framebuffer();
    fill_rect(fb, 0, 0, kWidth, kHeight, {19, 30, 46, 255});
    const render::Color gold{244, 210, 137, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int pages = std::max(1, (static_cast<int>(shops.size()) + 8) / 9);
    game::draw_text(fb, font, 18, 12,
                    "Establishments    " + std::to_string(page + 1) + " / " + std::to_string(pages),
                    gold, shadow);
    for (int row = 0; row < 9; ++row) {
        const auto i = static_cast<std::size_t>(page) * 9 + static_cast<std::size_t>(row);
        if (i >= shops.size())
            break;
        const auto& shop = *shops[i];
        const int y = 42 + row * 43;
        const auto room =
            std::ranges::find(session.buildings, shop.id, &world::SessionBuilding::building_id);
        const auto label =
            std::to_string(row + 1) + "   " + data::cp1252_to_utf8(shop.name) + "    " + shop.type;
        game::draw_text(fb, font, 18, y, game::fit_text(font, label, 425), gold, shadow);
        game::draw_text(fb, font, 450, y,
                        std::to_string(shop.opens) + "-" + std::to_string(shop.closes) +
                            (clock.open(shop.opens, shop.closes) ? "  Open" : "  Closed"),
                        gold, shadow);
        std::string info = data::cp1252_to_utf8(shop.proprietor);
        if (room != session.buildings.end() && !room->occupants.empty()) {
            info = room->occupants.front();
            if (room->occupants.size() > 1)
                info += " +" + std::to_string(room->occupants.size() - 1);
            if (!room->occupant_professions.empty()) {
                if (const auto* text = trade_talk.at(room->occupant_professions.front())) {
                    const auto& topic = text->days[static_cast<std::size_t>(clock.day() % 7)].topic;
                    if (!topic.empty())
                        info += "    " + data::cp1252_to_utf8(topic);
                }
            }
        }
        game::draw_text(fb, font, 46, y + 18, game::fit_text(font, info, 570), {190, 200, 215, 255},
                        shadow);
        fill_rect(fb, 18, y + 38, 605, 1, {77, 79, 79, 255});
        controls.add({16, y, 610, 39}, {Action::Key, '1' + row});
    }
    if (page > 0)
        controls.button(fb, font, {18, 440, 144, 29}, "< Previous", {Action::Directory, page - 1});
    if (page + 1 < pages)
        controls.button(fb, font, {170, 440, 144, 29}, "Next >", {Action::Directory, page + 1});
    controls.button(fb, font, {470, 440, 150, 29}, "Tab Close", {Action::Close});
}

}  // namespace starhaven::presentation
