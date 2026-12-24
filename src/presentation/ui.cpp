#include "core/lod/lod_archive.hpp"
#include "game/completion.hpp"
#include "game/enchant.hpp"
#include "game/inspect.hpp"
#include "game/interiors.hpp"
#include "game/sprites.hpp"
#include "game/temple.hpp"
#include "game/text.hpp"
#include "game/training.hpp"
#include "presentation/views.hpp"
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
void blit(render::Framebuffer& fb, const render::Texture& texture, int left, int top) {
    if (texture.empty()) {
        return;
    }
    auto pixels = fb.color();
    const auto source = texture.pixels();
    for (int y = 0; y < static_cast<int>(texture.height()); ++y) {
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

// The bottom `frac` of a vertical gauge, bottom-anchored the way a
// draining column reads.
void blit_gauge(render::Framebuffer& fb, const render::Texture& texture, int left, int top,
                float frac) {
    if (texture.empty() || frac <= 0.0f) {
        return;
    }
    const int height = static_cast<int>(texture.height());
    const int skip = height - std::min(height, static_cast<int>(frac * static_cast<float>(height)));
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

// The game's own screen furniture, placed by the pieces' own sizes: BORDER3
// (468x8) tops the view and BORDER4 (8x344) flanks it, which pins the 3D
// viewport at (8,8) 460x344 — the game's own; Border1.pcx (172x339) is the
// right column, Border2.pcx (469x109) the portrait bar and FOOTER (483x24)
// the message strip, each abutting the last exactly. The corner right of
// the portraits no shipped piece claims; it is filled dark and the engine's
// own readouts live there. `inferred` for the fit, the pieces' sizes are
// `observed`.
void draw_frame(render::SceneRenderer& scene, assets::AssetCache& cache) {
    blit(scene.framebuffer(), cache.icon("BORDER3"), 0, 0);
    blit(scene.framebuffer(), cache.icon("BORDER4"), 0, 8);
    blit(scene.framebuffer(), cache.icon("Border1.pcx"), 468, 0);
    blit(scene.framebuffer(), cache.icon("Border2.pcx"), 0, 352);
    blit(scene.framebuffer(), cache.icon("FOOTER"), 0, kHeight - 24);
    auto pixels = scene.framebuffer().color();
    const auto fill = [&](int x0, int y0, int x1, int y1) {
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const auto i =
                    (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
                pixels[i] = 24;
                pixels[i + 1] = 22;
                pixels[i + 2] = 20;
            }
        }
    };
    fill(468, 339, kWidth, kHeight - 24);
    fill(483, kHeight - 24, kWidth, kHeight);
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
void draw_book(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
               const game::Character& who, const data::SpellStatsTable& spells, int school_index,
               int pick, int readied_id, int school_points) {
    blit(scene.framebuffer(), cache.icon("Book"), 8, 8);
    const auto schools = schools_known(who);
    if (schools.empty()) {
        game::draw_text(scene.framebuffer(), font, 40, 40, who.name + " knows no spells",
                        render::Color{60, 40, 20, 255}, render::Color{0, 0, 0, 0});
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
        blit(scene.framebuffer(), cache.icon(tab), 8 + 460 - 42, 24 + static_cast<int>(i) * 38);
    }

    // The page: the school's emblem, then its spells in a grid.
    const auto prefix = std::string(kIconPrefix[static_cast<std::size_t>(school)]);
    blit(scene.framebuffer(), cache.icon(prefix + "000"), 30, 16);
    game::draw_text(scene.framebuffer(), font, 166, 40,
                    std::string(data::school_name(school)) + ", skill " +
                        std::to_string(school_points),
                    render::Color{70, 45, 20, 255}, render::Color{0, 0, 0, 0});

    std::vector<const data::SpellStatsEntry*> page;
    for (const int id : who.known_spells) {
        const auto* spell = spells.at(id);
        if (spell != nullptr && spell->school == school) {
            page.push_back(spell);
        }
    }
    pick = page.empty() ? 0 : std::clamp(pick, 0, static_cast<int>(page.size()) - 1);
    auto pixels = scene.framebuffer().color();
    const auto box = [&](int x0, int y0, int w, int h, render::Color c) {
        for (int y = y0; y < y0 + h; ++y) {
            for (int x = x0; x < x0 + w; ++x) {
                if (y > y0 + 1 && y < y0 + h - 2 && x > x0 + 1 && x < x0 + w - 2) {
                    continue;
                }
                const auto i =
                    (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
                pixels[i] = c.r;
                pixels[i + 1] = c.g;
                pixels[i + 2] = c.b;
            }
        }
    };
    for (std::size_t i = 0; i < page.size(); ++i) {
        const int col = static_cast<int>(i) % 4;
        const int row = static_cast<int>(i) / 4;
        const int x = 32 + col * 106;
        const int y = 104 + row * 68;
        const auto& icon = cache.icon(prefix + (page[i]->number < 10 ? "00" : "0") +
                                      std::to_string(page[i]->number));
        if (!icon.empty()) {
            blit(scene.framebuffer(), icon, x, y);
        } else {
            game::draw_text(scene.framebuffer(), font, x + 4, y + 18,
                            data::cp1252_to_utf8(page[i]->short_name),
                            render::Color{70, 45, 20, 255}, render::Color{0, 0, 0, 0});
        }
        game::draw_text(scene.framebuffer(), font, x, y + 54,
                        data::cp1252_to_utf8(page[i]->short_name), render::Color{80, 55, 25, 255},
                        render::Color{0, 0, 0, 0});
        if (static_cast<int>(i) == pick) {
            box(x - 3, y - 3, 100, 60, render::Color{170, 120, 30, 255});
        }
        if (page[i]->id == readied_id) {
            box(x - 6, y - 6, 106, 66, render::Color{60, 90, 160, 255});
        }
    }
    if (!page.empty()) {
        const auto* chosen = page[static_cast<std::size_t>(pick)];
        const int rank = game::rank_of(school_points);
        const int cost = rank >= 2   ? chosen->cost_master
                         : rank == 1 ? chosen->cost_expert
                                     : chosen->cost_normal;
        game::draw_text(scene.framebuffer(), font, 34, 326,
                        data::cp1252_to_utf8(chosen->name) + "  (" + std::to_string(cost) +
                            " sp)  Enter readies, B closes, 1-4 turn to a packmate",
                        render::Color{70, 45, 20, 255}, render::Color{0, 0, 0, 0});
    }
}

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
    if (eye_rank < 1) {
        return;
    }
    const auto dot = [&](const render::Vec3& at, render::Color colour) {
        int x = 0, y = 0;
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
    if (eye_rank >= 2) {
        for (const auto& object : session.objects) {
            dot(object.position, {220, 200, 80, 255});
        }
    }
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
    const auto line = [&](int x0, int y0, int x1, int y1, render::Color c) {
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
    };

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
        for (const auto& f : session.blv.faces) {
            // Up in the file is z: the collision build passes the normal
            // as (nx, nz, ny), so a floor is a face whose nz looks up.
            if (f.invisible() || f.vertex_count < 3 || f.nz() < 0.7f) {
                continue;
            }
            for (std::size_t k = 0; k < f.vertex_count; ++k) {
                const auto& a = session.blv.vertices[f.vertex_ids[k]];
                const auto& b = session.blv.vertices[f.vertex_ids[(k + 1) % f.vertex_count]];
                int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
                place(world::to_render_space(a.x, a.y, a.z), x0, y0);
                place(world::to_render_space(b.x, b.y, b.z), x1, y1);
                line(x0, y0, x1, y1, {150, 140, 110, 255});
            }
        }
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
    line(ax, ay, ax + static_cast<int>(heading_x * 9.0f), ay - static_cast<int>(heading_z * 9.0f),
         {235, 60, 40, 255});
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
        game::draw_text(scene.framebuffer(), font, 8 + kColumns[i], 52, party[i].name, white,
                        shadow);
    }
    int y = 72;
    const auto row = [&](const std::string& label, auto value) {
        game::draw_text(scene.framebuffer(), font, 26, y, label, dim, shadow);
        for (std::size_t i = 0; i < party.size(); ++i) {
            game::draw_text(scene.framebuffer(), font, 8 + kColumns[i], y, value(party[i]), white,
                            shadow);
        }
        y += line;
    };
    row("Class", [](const game::Character& who) { return who.class_name; });
    row("Level", [](const game::Character& who) { return std::to_string(who.level); });
    for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
        row(std::string(game::stat_label(stats, a)).substr(0, 8), [a](const game::Character& who) {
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

// The options the engine actually has to offer, on the game's own panel.
void draw_options(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                  int scale, bool fullscreen, bool turn_based, bool always_run, bool loud_music) {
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
    blit(scene.framebuffer(), cache.icon("Options"), 8, 8);
    const render::Color white{235, 230, 205, 255};
    const render::Color dim{190, 185, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 4;
    int y = 40;
    game::draw_text(scene.framebuffer(), font, 34, y, "Options", white, shadow);
    y += line * 2;
    const auto say = [&](const std::string& text, bool on) {
        game::draw_text(scene.framebuffer(), font, 34, y, text + (on ? "  on" : "  off"), white,
                        shadow);
        y += line;
    };
    game::draw_text(scene.framebuffer(), font, 34, y,
                    "Window scale  " + std::to_string(scale) + "x   (--scale N)", white, shadow);
    y += line;
    say("Fullscreen    (F11)", fullscreen);
    say("Turn-based    (Enter)", turn_based);
    y += line;
    game::draw_text(scene.framebuffer(), font, 34, y, "From the install's own MM6.ini:", dim,
                    shadow);
    y += line;
    say("  AlwaysRun", always_run);
    say("  LoudMusic", loud_music);
    game::draw_text(scene.framebuffer(), font, 34, 320, "any key closes", dim, shadow);
}

// The character sheet, on the game's own four pages: fr_stats, fr_skill,
// fr_inven and fr_award each frame what their name says, and the arrows
// turn between them. The fields keep the design tables' own names.
void draw_sheet(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                const game::Character& who, const data::DescriptionTable& stats,
                const data::DescriptionTable& classes, std::int64_t minute,
                const data::JournalTable& awards, const std::set<int>& earned, int page,
                const data::ItemStatsTable& items) {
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

    const render::Color white{230, 230, 230, 255};
    const render::Color dim{170, 170, 170, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;

    constexpr std::array<const char*, 4> kPages{"fr_stats", "fr_skill", "fr_inven", "fr_award"};
    constexpr std::array<const char*, 4> kTitles{"statistics", "skills", "inventory", "honors"};
    page = std::clamp(page, 0, 3);
    if (page != 2) {
        blit(scene.framebuffer(), cache.icon(kPages[static_cast<std::size_t>(page)]), 8, 100);
    }
    blit(scene.framebuffer(),
         cache.icon(game::portrait_entry(who.face, game::portrait_frame_of(who, false))), 24, 28);
    game::draw_text(scene.framebuffer(), font, 100, 30, who.name, white, shadow);
    game::draw_text(scene.framebuffer(), font, 100, 30 + line,
                    who.class_name + ", level " + std::to_string(who.level), dim, shadow);
    game::draw_text(scene.framebuffer(), font, 300, 30,
                    std::string(kTitles[static_cast<std::size_t>(page)]) +
                        "  (left/right turn the page)",
                    dim, shadow);

    if (page == 0) {
        // The seven attributes, named and ordered by stats.txt itself.
        int y = 134;
        for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
            const std::string_view label = game::stat_label(stats, a);
            const int value = who.attribute(static_cast<game::Attribute>(a));
            const int bonus = game::attribute_bonus(value);
            std::string text = std::string(label) + "  " + std::to_string(value);
            if (who.temp_attributes[a] > 0) {
                text += " (of it +" + std::to_string(who.temp_attributes[a]) + " temporary)";
            }
            text += bonus == 0 ? ""
                               : (bonus > 0 ? "  +" + std::to_string(bonus)
                                            : "  " + std::to_string(bonus));
            game::draw_text(scene.framebuffer(), font, 24, y, text, white, shadow);
            y += line;
        }

        // The named conditions the potions set, with the sheet's own hours.
        std::string active;
        const auto note = [&](const char* name, std::int64_t until) {
            if (until > minute) {
                active += (active.empty() ? "" : ", ");
                active += name;
            }
        };
        note("hasted", who.haste_until);
        note("blessed", who.bless_until);
        note("heroic", who.heroism_until);
        note("stone skin", who.stone_skin_until);
        if (who.temp_armor > 0) {
            active += (active.empty() ? "" : ", ");
            active += "+" + std::to_string(who.temp_armor) + " AC until rest";
        }
        if (!active.empty()) {
            game::draw_text(scene.framebuffer(), font, 24, y + line, active,
                            render::Color{170, 215, 170, 255}, shadow);
        }

        // And the derived numbers, in the same order the table lists them.
        y = 134;
        const std::array<std::pair<std::size_t, std::string>, 5> derived{{
            {7, std::to_string(who.hit_points) + " / " + std::to_string(who.max_hit_points)},
            {8, std::to_string(who.armor_class)},
            {9, std::to_string(who.spell_points) + " / " + std::to_string(who.max_spell_points)},
            {12, std::to_string(who.age)},
            {14, std::to_string(who.experience)},
        }};
        for (const auto& [row, value] : derived) {
            game::draw_text(scene.framebuffer(), font, 260, y,
                            std::string(game::stat_label(stats, row)) + "  " + value, white,
                            shadow);
            y += line;
        }

        // What the class is, in the designers' own words, below.
        if (const auto* described = classes.find(who.class_name);
            described != nullptr && !described->text.empty()) {
            const std::string text = data::cp1252_to_utf8(described->text.front());
            int x = 24;
            int wrap_y = 300;
            std::string word;
            for (std::size_t i = 0; i <= text.size(); ++i) {
                const char ch = i < text.size() ? text[i] : ' ';
                if (ch != ' ' && ch != '\n') {
                    word += ch;
                    continue;
                }
                const int width = font.text_width(word + " ");
                if (x + width > kWidth - 24) {
                    x = 24;
                    wrap_y += line;
                }
                if (wrap_y < kHeight - line * 2 - 6) {
                    game::draw_text(scene.framebuffer(), font, x, wrap_y, word, dim, shadow);
                }
                x += width;
                word.clear();
            }
        }
    } else if (page == 1) {
        // Every skill held, with what raising it would cost. The staircase
        // is the engine's own; the effects are the table's lines.
        int y = 134;
        game::draw_text(scene.framebuffer(), font, 24, y,
                        "Skills  (" + std::to_string(who.skill_points) + " to spend)", white,
                        shadow);
        y += line;
        int numbered = 5;
        for (const auto& [skill, packed] : who.skills) {
            // The stored byte is points and rank together; the sheet used to
            // print it raw, so a master's five points read as 133.
            const int points = game::skill_points(packed);
            const int rank = game::skill_rank(packed);
            std::string label = (numbered <= 9 ? std::to_string(numbered) + "  " : "   ") + skill +
                                "  " + std::to_string(points) + " " +
                                std::string(game::kRankNames[static_cast<std::size_t>(rank)]) +
                                "  (raise for " + std::to_string(game::raise_cost(points)) + ")";
            if (rank < 2) {
                label += ", " + std::string(game::kRankNames[static_cast<std::size_t>(rank + 1)]) +
                         " for " + std::to_string(game::teach_price(rank + 1)) + " gold";
            }
            game::draw_text(scene.framebuffer(), font, 24, y, label,
                            who.skill_points >= game::raise_cost(points) ? white : dim, shadow);
            y += line;
            ++numbered;
            if (y > kHeight - line * 2) {
                break;
            }
        }
    } else if (page == 2) {
        draw_doll(scene, cache, items, who);
        game::draw_text(scene.framebuffer(), font, 24, kHeight - line - 8,
                        "the pack key opens the grid itself", dim, shadow);
    } else {
        // The honors the quests set, worded by Awards.txt itself — all of
        // them, on their own page.
        int y = 134;
        game::draw_text(scene.framebuffer(), font, 24, y, "Honors", white, shadow);
        y += line;
        for (const auto& row : awards.entries()) {
            if (!earned.contains(row.bit) || !row.has_text()) {
                continue;
            }
            if (y > kHeight - line * 2) {
                game::draw_text(scene.framebuffer(), font, 32, y, "...", dim, shadow);
                break;
            }
            game::draw_text(scene.framebuffer(), font, 32, y, data::cp1252_to_utf8(row.text), dim,
                            shadow);
            y += line;
        }
        if (earned.empty()) {
            game::draw_text(scene.framebuffer(), font, 32, y, "none yet", dim, shadow);
        }
    }
}

// Who is in the party, seated in the portrait bar's own ovals: Border2's
// dark seats sit 113 pixels apart starting at x=22, with a narrow gauge
// groove either side of each — both measured from the art itself. The face
// wears the frame its condition picks from the portrait sheet's own 53.
// Hits fill the left groove and mana the right; which is which the art
// does not say. `inferred`
void draw_party_strip(render::SceneRenderer& scene, assets::AssetCache& cache,
                      const std::array<game::Character, 4>& party,
                      const std::array<bool, 4>& wincing) {
    for (std::size_t i = 0; i < party.size(); ++i) {
        const auto& who = party[i];
        const int left = 22 + static_cast<int>(i) * 113;
        const int frame = game::portrait_frame_of(who, wincing[i]);
        blit(scene.framebuffer(), cache.icon(game::portrait_entry(who.face, frame)), left, 361);
        if (who.max_hit_points > 0) {
            const float hits = std::clamp(static_cast<float>(who.hit_points) /
                                              static_cast<float>(who.max_hit_points),
                                          0.0f, 1.0f);
            blit_gauge(scene.framebuffer(), cache.icon("HITSFULL"), left - 8, 361, hits);
        }
        if (who.max_spell_points > 0) {
            const float mana = std::clamp(static_cast<float>(who.spell_points) /
                                              static_cast<float>(who.max_spell_points),
                                          0.0f, 1.0f);
            blit_gauge(scene.framebuffer(), cache.icon("MANAFULL"), left + 65, 361, mana);
        }
    }
}

// Shaping the party before the world starts, in the game's own hall:
// `Makeme.pcx` is the whole screen — four marble columns, each with an
// oval seat, a name plate and a green slab — under the `MAKETOP` band.
// The seats sit at x 17, 176, 334 and 493, measured from the art. The
// twelve portraits, the six base classes and the names are the game's
// own; the rolled numbers are this engine's and the sheet says so.
void draw_creation(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                   const std::array<game::Character, 4>& party, int slot,
                   const data::DescriptionTable& stats, const data::DescriptionTable& classes,
                   std::string_view message) {
    if (font.glyph_count() == 0) {
        return;
    }
    // MAKETOP is cut out where a sky shows through; MAKESKY is that sky.
    blit(scene.framebuffer(), cache.icon("MAKESKY"), 0, 0);
    blit(scene.framebuffer(), cache.icon("MAKETOP"), 0, 0);
    blit(scene.framebuffer(), cache.icon("Makeme.pcx"), 0, 23);

    const render::Color white{230, 230, 230, 255};
    const render::Color dim{190, 190, 185, 255};
    const render::Color mark{235, 225, 170, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    constexpr std::array<int, 4> kSeats{17, 176, 334, 493};

    for (int i = 0; i < 4; ++i) {
        const auto& who = party[static_cast<std::size_t>(i)];
        const int x = kSeats[static_cast<std::size_t>(i)];
        blit(scene.framebuffer(), cache.icon(game::portrait_entry(who.face)), x, 35);
        // The name on its plate, the class atop the green slab.
        game::draw_text(scene.framebuffer(), font, x - 6, 124,
                        std::to_string(i + 1) + " " + who.name, i == slot ? mark : dim, shadow);
        int y = 152;
        game::draw_text(scene.framebuffer(), font, x - 6, y, who.class_name,
                        i == slot ? mark : white, shadow);
        y += line + 4;
        for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
            game::draw_text(scene.framebuffer(), font, x - 6, y,
                            std::string(game::stat_label(stats, a)).substr(0, 4) + "  " +
                                std::to_string(who.attribute(static_cast<game::Attribute>(a))),
                            white, shadow);
            y += line;
        }
        y += 4;
        game::draw_text(scene.framebuffer(), font, x - 6, y,
                        "hp " + std::to_string(who.max_hit_points) + "  sp " +
                            std::to_string(who.max_spell_points),
                        dim, shadow);
    }

    // The wide panel along the bottom: the chosen one's class, described.
    const auto& who = party[static_cast<std::size_t>(slot)];
    if (const auto* described = classes.find(who.class_name);
        described != nullptr && !described->text.empty()) {
        const std::string text = data::cp1252_to_utf8(described->text.front());
        std::string word;
        int x = 44;
        int y = 396;
        for (std::size_t i = 0; i <= text.size(); ++i) {
            const char ch = i < text.size() ? text[i] : ' ';
            if (ch != ' ') {
                word += ch;
                continue;
            }
            const int width = font.text_width(word + " ");
            if (x + width > 470) {
                x = 44;
                y += line;
            }
            if (y < kHeight - line - 4) {
                game::draw_text(scene.framebuffer(), font, x, y, word, white, shadow);
            }
            x += width;
            word.clear();
        }
    }
    game::draw_text(scene.framebuffer(), font, 8, 6,
                    "1-4 choose, C class, F face, N name, R reroll (the rolls are this "
                    "engine's own), Enter begins",
                    dim, shadow);
    if (!message.empty()) {
        game::draw_text(scene.framebuffer(), font, 8, 6 + line + 2, message,
                        render::Color{240, 165, 125, 255}, shadow);
    }
}

void draw_save_selection(render::SceneRenderer& scene, const image::Font& font,
                         const std::array<game::SaveSlotInfo, game::kSaveSlotCount>& slots,
                         int selected, std::string_view message) {
    auto pixels = scene.framebuffer().color();
    std::fill(pixels.begin(), pixels.end(), 18);
    if (font.glyph_count() == 0) {
        return;
    }
    const render::Color white{232, 232, 226, 255};
    const render::Color dim{165, 165, 160, 255};
    const render::Color mark{245, 220, 135, 255};
    const render::Color warning{240, 165, 125, 255};
    const render::Color shadow{0, 0, 0, 255};
    game::draw_text(scene.framebuffer(), font, 52, 30, "Load a saved party", mark, shadow);
    game::draw_text(scene.framebuffer(), font, 52, 52,
                    "Arrows choose, Enter or Load opens, Escape returns", dim, shadow);

    constexpr int kFirstRowY = 84;
    constexpr int kRowHeight = 32;
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const auto& slot = slots[index];
        const int y = kFirstRowY + static_cast<int>(index) * kRowHeight;
        if (static_cast<int>(index) == selected) {
            draw_border(scene.framebuffer(), 48, y - 5, 544, 27, mark);
        }
        std::string label = std::to_string(slot.slot) + "  ";
        if (slot.loadable()) {
            label += slot.map_name + "  -  day " + std::to_string(slot.day);
        } else {
            label += std::string(game::save_slot_status_name(slot.status));
            if (slot.status == game::SaveSlotStatus::MissingMap && !slot.map_file.empty()) {
                label += "  -  " + slot.map_file;
            }
        }
        const render::Color color = slot.loadable()                              ? white
                                    : slot.status == game::SaveSlotStatus::Empty ? dim
                                                                                 : warning;
        game::draw_text(scene.framebuffer(), font, 58, y, label, color, shadow);
    }
    draw_border(scene.framebuffer(), 390, 392, 92, 31, mark);
    draw_border(scene.framebuffer(), 492, 392, 92, 31, dim);
    game::draw_text(scene.framebuffer(), font, 415, 401, "Load", white, shadow);
    game::draw_text(scene.framebuffer(), font, 516, 401, "Back", white, shadow);
    if (!message.empty()) {
        game::draw_text(scene.framebuffer(), font, 52, 440, message, warning, shadow);
    }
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

    if (const auto* armor = worn(data::ItemEquipType::Armor);
        armor != nullptr && armor->picture.size() > 4) {
        // "chn1icon" wears as "chn1bod", centred on the body with its top at
        // the shoulder line. The rule is calibrated by eye. `inferred`
        const std::string stem = armor->picture.substr(0, armor->picture.size() - 4);
        const render::Texture& torso = cache.icon(stem + "bod");
        blit(scene.framebuffer(), torso, kBodyLeft + (114 - static_cast<int>(torso.width())) / 2,
             kBodyTop + 60);
    }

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

void draw_pack(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
               const game::Character& who, const game::Pack& pack,  // NOLINT
               const data::ItemStatsTable& items, const data::StandardBonusTable& standard,
               const data::SpecialBonusTable& special, int cursor_x, int cursor_y, int sale_offer) {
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
    const render::Color dim{160, 160, 160, 255};
    const render::Color shadow{0, 0, 0, 255};
    constexpr int kLeft = 40;
    constexpr int kTop = 60;

    game::draw_text(scene.framebuffer(), font, kLeft, 24,
                    who.name + " is carrying " + std::to_string(pack.size()) +
                        (pack.size() == 1 ? " thing" : " things"),
                    white, shadow);

    // The empty grid first, so a pack with nothing in it still reads as a pack.
    for (int y = 0; y <= game::kPackHeight; ++y) {
        const int py = kTop + y * game::kCellSize;
        for (int x = 0; x < game::kPackWidth * game::kCellSize; ++x) {
            const int px = kLeft + x;
            if (px < 0 || px >= kWidth || py < 0 || py >= kHeight) {
                continue;
            }
            const auto i =
                (static_cast<std::size_t>(py) * kWidth + static_cast<std::size_t>(px)) * 4;
            pixels[i] = 70;
            pixels[i + 1] = 70;
            pixels[i + 2] = 60;
        }
    }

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
        for (int d = 0; d < game::kCellSize; ++d) {
            for (const auto [ex, ey] : {std::pair{px + d, py},
                                        {px + d, py + game::kCellSize},
                                        {px, py + d},
                                        {px + game::kCellSize, py + d}}) {
                if (ex >= 0 && ex < kWidth && ey >= 0 && ey < kHeight) {
                    const auto i =
                        (static_cast<std::size_t>(ey) * kWidth + static_cast<std::size_t>(ex)) * 4;
                    pixels[i] = 230;
                    pixels[i + 1] = 220;
                    pixels[i + 2] = 150;
                }
            }
        }
        if (const auto* under = pack.at(cursor_x, cursor_y); under != nullptr) {
            const auto* row = items.at(static_cast<std::size_t>(under->item_id));
            if (row != nullptr) {
                std::string line =
                    under->identified || row->unidentified_name.empty()
                        ? data::cp1252_to_utf8(row->name)
                        : data::cp1252_to_utf8(row->unidentified_name) + " (unidentified)";
                if (sale_offer >= 0) {
                    line +=
                        "   the counter pays " + std::to_string(sale_offer) + " gold, S sells";
                }
                game::draw_text(scene.framebuffer(), font, kLeft + 200, 24, line, white, shadow);
            }
        }
    }

    // And the list, since the art alone does not say what anything is worth.
    int y = kTop + (game::kPackHeight + 1) * game::kCellSize + 6;
    for (const auto& carried : pack.items()) {
        const auto* row = items.at(static_cast<std::size_t>(carried.item_id));
        if (row == nullptr || y > kHeight - font.height() - 20) {
            continue;
        }
        // An unidentified thing shows its table's own unknown name and
        // keeps its worth to itself.
        const std::string label =
            carried.identified || row->unidentified_name.empty()
                ? data::cp1252_to_utf8(game::enchanted_name(
                      row->name, standard.at(static_cast<std::size_t>(carried.standard_bonus)),
                      special.at(static_cast<std::size_t>(carried.special_bonus)))) +
                      "  " + std::to_string(row->value) + " gold"
                : data::cp1252_to_utf8(row->unidentified_name) + "  (unidentified)";
        game::draw_text(scene.framebuffer(), font, kLeft, y, label, dim, shadow);
        y += font.height() + 1;
    }

    draw_doll(scene, cache, items, who);

    // What this character is wearing, beside the grid.
    int worn_y = kTop;
    for (std::size_t i = 0; i < game::kSlotCount; ++i) {
        const int id = who.equipped[i];
        if (id <= 0) {
            continue;
        }
        const auto* row = items.at(static_cast<std::size_t>(id));
        if (row == nullptr) {
            continue;
        }
        game::draw_text(
            scene.framebuffer(), font, kLeft + game::kPackWidth * game::kCellSize + 12, worn_y,
            std::string(game::slot_name(static_cast<game::Slot>(i))) + ": " +
                data::cp1252_to_utf8(row->name) + (who.equipped_broken[i] ? " (broken)" : ""),
            white, shadow);
        worn_y += font.height() + 1;
    }

    game::draw_text(scene.framebuffer(), font, kLeft, kHeight - font.height() - 8,
                    "arrows choose, E wears, U drinks, M mixes from the chosen cell, I closes", dim,
                    shadow);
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
        if (!scene.project_point({at.x, at.y + kLift, at.z}, p)) {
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
        const int x = static_cast<int>(p.x) - font.text_width(text) / 2;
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
    const int box_w = widest + kPad * 2;
    const int box_h = rows * line_height + kPad * 2;
    const int x0 = kWidth - box_w - 4;
    const int y0 = kHeight - box_h - 26;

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
    game::draw_text(scene.framebuffer(), font, x0 + kPad, y, what.title,
                    render::Color{255, 236, 170, 255}, render::Color{0, 0, 0, 255});
    y += line_height;
    for (const auto& line : what.lines) {
        game::draw_text(scene.framebuffer(), font, x0 + kPad, y, line,
                        render::Color{220, 220, 220, 255}, render::Color{0, 0, 0, 255});
        y += line_height;
    }
}

// A directory of the establishments the design table places on this map,
// drawn down the left edge. They have no position in the world, so a list is
// the honest way to show them.
void draw_directory(render::SceneRenderer& scene, const image::Font& font,
                    const world::MapSession& session, const game::GameClock& clock,
                    const data::ProfessionTextTable& trade_talk) {
    if (session.buildings.empty() || font.glyph_count() == 0) {
        return;
    }
    const int line_height = font.height() + 1;
    const int rows =
        std::min<int>(static_cast<int>(session.buildings.size()), (kHeight - 60) / line_height);

    auto pixels = scene.framebuffer().color();
    const int box_h = rows * line_height + 12;
    for (int y = 30; y < 30 + box_h && y < kHeight; ++y) {
        for (int x = 0; x < kWidth / 2; ++x) {
            const auto i = (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
            pixels[i] = static_cast<std::uint8_t>(pixels[i] / 4);
            pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 4);
            pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 4);
        }
    }

    int y = 36;
    for (int i = 0; i < rows; ++i) {
        const auto& b = session.buildings[static_cast<std::size_t>(i)];
        // Open or shut, against the hours 2DEvents.txt gives this one.
        std::string line = b.name + "  (" + b.type + ", " + std::to_string(b.opens) + "-" +
                           std::to_string(b.closes) +
                           (clock.open(b.opens, b.closes) ? ", open)" : ", shut)");
        if (!b.occupants.empty()) {
            line += "  \x97 " + b.occupants.front();
            if (b.occupants.size() > 1) {
                line += " +" + std::to_string(b.occupants.size() - 1);
            }
            // What that trade has to say on today's day of the week.
            const int profession =
                b.occupant_professions.empty() ? 0 : b.occupant_professions.front();
            if (const auto* said = trade_talk.at(profession); said != nullptr) {
                const std::size_t day = static_cast<std::size_t>(clock.day() % 7);
                if (!said->days[day].topic.empty()) {
                    line += "  on " + std::string(clock.weekday()) + ": " +
                            data::cp1252_to_utf8(said->days[day].topic);
                }
            }
        }
        game::draw_text(scene.framebuffer(), font, 8, y, line, render::Color{220, 220, 220, 255},
                        render::Color{0, 0, 0, 255});
        y += line_height;
    }
    if (rows < static_cast<int>(session.buildings.size())) {
        game::draw_text(
            scene.framebuffer(), font, 8, y,
            "... " + std::to_string(session.buildings.size() - static_cast<std::size_t>(rows)) +
                " more",
            render::Color{160, 160, 160, 255}, render::Color{0, 0, 0, 255});
    }
}

}  // namespace starhaven::presentation
