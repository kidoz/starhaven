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

// A temple's counter: the two verbs its margin notes name, at its own Val.
// The service screens' shared dressing: the darkened room, `BACKEVT`'s
// marble panel on the left with the establishment's name, trade and
// proprietor written down it, and the footer strip carrying the keys.
// The words keep to the panel's right.
void dress_service(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                   const data::BuildingStatsEntry& shop) {
    auto pixels = scene.framebuffer().color();
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const auto i = (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
            pixels[i] = static_cast<std::uint8_t>(pixels[i] / 6);
            pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 6);
            pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 6);
        }
    }
    // The establishment's own room, when the Picture column's video is in
    // the install: its first frame fills the viewport, dimmed to half so
    // the words read over it. Without it, the marble panel as before.
    const std::string_view video = game::interior_video(shop.picture);
    const render::Texture& room =
        video.empty() ? cache.interior(std::string()) : cache.interior(std::string(video));
    const int line = font.height() + 2;
    if (!room.empty()) {
        blit(scene.framebuffer(), room, 8, 8);
        for (int y = 8; y < 352; ++y) {
            for (int x = 8; x < 468; ++x) {
                const auto i =
                    (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
                pixels[i] = static_cast<std::uint8_t>(pixels[i] / 2);
                pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 2);
                pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 2);
            }
        }
        int y = 44;
        for (const std::string& text : {data::cp1252_to_utf8(shop.name), std::string(shop.type),
                                        data::cp1252_to_utf8(shop.proprietor)}) {
            game::draw_text(scene.framebuffer(), font, 26, y, text,
                            render::Color{225, 220, 195, 255}, render::Color{0, 0, 0, 255});
            y += line + 2;
        }
    } else {
        blit(scene.framebuffer(), cache.icon("BACKEVT"), 16, 40);
        int y = 56;
        for (const std::string& text : {data::cp1252_to_utf8(shop.name), std::string(shop.type),
                                        data::cp1252_to_utf8(shop.proprietor)}) {
            game::draw_text(scene.framebuffer(), font, 26, y, text,
                            render::Color{225, 220, 195, 255}, render::Color{0, 0, 0, 255});
            y += line + 2;
        }
    }
    blit(scene.framebuffer(), cache.icon("FOOTER"), 0, kHeight - 24);
}

void draw_temple(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                 const data::BuildingStatsEntry& shop, const std::array<game::Character, 4>& party,
                 int gold, const std::string& said) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    const game::TempleService service = game::temple_service(shop);
    std::string terms = "you have " + std::to_string(gold) + " gold; healing costs " +
                        std::to_string(game::heal_price(shop));
    if (!service.heals_eradicated || !service.heals_dead || !service.heals_stone) {
        terms += "; this house cannot mend";
        if (!service.heals_dead) {
            terms += " the dead,";
        }
        if (!service.heals_stone) {
            terms += " the stoned,";
        }
        if (!service.heals_eradicated) {
            terms += " the eradicated";
        }
        if (terms.back() == ',') {
            terms.pop_back();
        }
    }
    game::draw_text(scene.framebuffer(), font, 190, y, terms, dim, shadow);
    y += line * 2;
    for (std::size_t i = 0; i < party.size(); ++i) {
        const auto& who = party[i];
        std::string text = std::to_string(i + 1) + "  " + who.name + "  " +
                           std::to_string(who.hit_points) + "/" +
                           std::to_string(who.max_hit_points);
        const bool needs = who.hit_points < who.max_hit_points ||
                           who.spell_points < who.max_spell_points || who.poisoned > 0;
        if (who.poisoned > 0) {
            text += "  poisoned";
        }
        if (who.hit_points <= 0) {
            text += "  down";
        }
        if (!needs) {
            text += "  whole";
        }
        game::draw_text(scene.framebuffer(), font, 190, y, text, needs ? white : dim, shadow);
        y += line;
    }
    if (!said.empty()) {
        y += line;
        game::draw_text(scene.framebuffer(), font, 190, y, said, render::Color{235, 225, 170, 255},
                        shadow);
    }
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 17,
                    "1-4 heal a character, 5 donate, T talk, B closes", dim, shadow);
}

// A bank's counter: the balance, and the sheet's own two verbs.
void draw_bank(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
               const data::BuildingStatsEntry& shop, int gold, int balance,
               const std::string& said) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    game::draw_text(scene.framebuffer(), font, 190, y,
                    "you carry " + std::to_string(gold) + " gold; the vault holds " +
                        std::to_string(balance),
                    dim, shadow);
    y += line * 2;
    game::draw_text(scene.framebuffer(), font, 190, y, "1  deposit 100", white, shadow);
    y += line;
    game::draw_text(scene.framebuffer(), font, 190, y, "2  deposit all", white, shadow);
    y += line;
    game::draw_text(scene.framebuffer(), font, 190, y, "3  withdraw 100", white, shadow);
    y += line;
    game::draw_text(scene.framebuffer(), font, 190, y, "4  withdraw all", white, shadow);
    y += line;
    if (!said.empty()) {
        y += line;
        game::draw_text(scene.framebuffer(), font, 190, y, said, render::Color{235, 225, 170, 255},
                        shadow);
    }
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 17,
                    "T talk to whoever is here, B closes", dim, shadow);
}

// A training hall's counter: who can train, to what, and for how much.
void draw_training(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                   const data::BuildingStatsEntry& shop,
                   const std::array<game::Character, 4>& party, int gold, const std::string& said) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    std::string ceiling = "you have " + std::to_string(gold) + " gold";
    if (const int top = game::max_level_of(shop); top > 0) {
        ceiling += "; this hall trains to level " + std::to_string(top);
    }
    game::draw_text(scene.framebuffer(), font, 190, y, ceiling, dim, shadow);
    y += line * 2;

    for (std::size_t i = 0; i < party.size(); ++i) {
        const auto& who = party[i];
        const game::TrainingOffer offer = game::training_offer(shop, who);
        std::string text =
            std::to_string(i + 1) + "  " + who.name + " \x97 level " + std::to_string(who.level);
        bool ready = false;
        if (offer.to_level == 0) {
            text += ", beyond this hall";
        } else if (offer.experience_needed > 0) {
            text += ", needs " + std::to_string(offer.experience_needed) +
                    " more experience for level " + std::to_string(offer.to_level);
        } else {
            text += ", ready for level " + std::to_string(offer.to_level) + " \x97 " +
                    std::to_string(offer.cost) + " gold";
            ready = offer.cost <= gold;
        }
        game::draw_text(scene.framebuffer(), font, 190, y, text, ready ? white : dim, shadow);
        y += line;
    }
    if (!said.empty()) {
        y += line;
        game::draw_text(scene.framebuffer(), font, 190, y, said, render::Color{235, 225, 170, 255},
                        shadow);
    }
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 17,
                    "1-4 train a character, T talk to whoever is here, B closes", dim, shadow);
}

// A travel counter: where the rides go, when they leave, and the fare.
void draw_travel(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                 const data::BuildingStatsEntry& shop, const std::vector<game::TravelRoute>& routes,
                 int fare, const game::GameClock& clock, int gold, const std::string& said) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    game::draw_text(scene.framebuffer(), font, 190, y,
                    "you have " + std::to_string(gold) + " gold; today is " +
                        std::string(clock.weekday()),
                    dim, shadow);
    y += line * 2;

    static constexpr std::array<std::string_view, 7> kShortDays{"Su", "M", "Tu", "W",
                                                                "Th", "F", "Sa"};
    for (std::size_t i = 0; i < routes.size(); ++i) {
        const auto& route = routes[i];
        std::string text = std::to_string(i + 1) + "  " + route.destination + "  \x97 leaves";
        for (std::size_t d = 0; d < kShortDays.size(); ++d) {
            if (route.leaves[d]) {
                text += " " + std::string(kShortDays[d]);
            }
        }
        text += ", " + std::to_string(route.days) + (route.days == 1 ? " day, " : " days, ") +
                std::to_string(fare) + " gold";
        if (route.leaves_on(clock.day())) {
            text += "  (leaves today)";
        }
        game::draw_text(scene.framebuffer(), font, 190, y, text,
                        route.leaves_on(clock.day()) && fare <= gold ? white : dim, shadow);
        y += line;
    }
    if (routes.empty()) {
        game::draw_text(scene.framebuffer(), font, 190, y, "No rides leave from here.", dim,
                        shadow);
        y += line;
    }
    if (!said.empty()) {
        y += line;
        game::draw_text(scene.framebuffer(), font, 190, y, said, render::Color{235, 225, 170, 255},
                        shadow);
    }
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 17,
                    "1-3 ride, T talk to whoever is here, B closes", dim, shadow);
}

// A shop's counter: what it has, what it wants for it, and what the
// shopkeeper says about the state of your purse.
void draw_shop(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
               const data::BuildingStatsEntry& shop, const std::vector<game::StockItem>& stock,
               const data::ItemStatsTable& items, const data::MerchantTextTable&, int gold,
               const std::string& said, int pick) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);

    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    game::draw_text(scene.framebuffer(), font, 190, y, "you have " + std::to_string(gold) + " gold",
                    dim, shadow);
    y += line * 2;

    // The goods themselves, laid out on the room in a grid: each item's
    // own picture, its price under it, the arrows walking the shelf and
    // Enter buying what the gold border holds. The grid's spacing is the
    // engine's own.
    const std::size_t shown = std::min<std::size_t>(stock.size(), 9);
    auto pixels = scene.framebuffer().color();
    const auto box = [&](int x0, int y0, int w, int h, render::Color c) {
        for (int by = y0; by < y0 + h; ++by) {
            for (int bx = x0; bx < x0 + w; ++bx) {
                if (by > y0 + 1 && by < y0 + h - 2 && bx > x0 + 1 && bx < x0 + w - 2) {
                    continue;
                }
                if (bx < 8 || bx >= 468 || by < 8 || by >= 352) {
                    continue;
                }
                const auto i =
                    (static_cast<std::size_t>(by) * kWidth + static_cast<std::size_t>(bx)) * 4;
                pixels[i] = c.r;
                pixels[i + 1] = c.g;
                pixels[i + 2] = c.b;
            }
        }
    };
    // A rack, not a table: the art hangs at its full length in narrow
    // slots, the way the game's own shelves overlap their goods.
    const int pitch = shown > 0 ? std::min<int>(120, 420 / static_cast<int>(shown)) : 0;
    for (std::size_t i = 0; i < shown; ++i) {
        const auto* row = items.at(static_cast<std::size_t>(stock[i].item_id));
        if (row == nullptr) {
            continue;
        }
        const int cx = 28 + static_cast<int>(i) * pitch;
        const auto& picture = cache.icon(row->picture);
        if (!picture.empty()) {
            blit(scene.framebuffer(), picture, cx, 64);
        }
        game::draw_text(scene.framebuffer(), font, cx, 300 + (static_cast<int>(i) % 2) * 14,
                        std::to_string(i + 1) + " " + std::to_string(stock[i].price) + "g",
                        stock[i].price <= gold ? white : dim, shadow);
        if (static_cast<int>(i) == pick) {
            box(cx - 4, 58, pitch, 256, render::Color{200, 160, 40, 255});
        }
    }
    if (!stock.empty() && pick >= 0 && static_cast<std::size_t>(pick) < shown) {
        if (const auto* row =
                items.at(static_cast<std::size_t>(stock[static_cast<std::size_t>(pick)].item_id));
            row != nullptr) {
            game::draw_text(scene.framebuffer(), font, 190, y,
                            data::cp1252_to_utf8(row->name) + "  " +
                                std::to_string(stock[static_cast<std::size_t>(pick)].price) +
                                " gold",
                            white, shadow);
        }
    }
    if (stock.empty()) {
        game::draw_text(scene.framebuffer(), font, 190, y, "The shelves are bare.", dim, shadow);
    }

    // The shopkeeper's own words, from Merchant.txt.
    if (!said.empty()) {
        game::draw_text(scene.framebuffer(), font, 36, 330, said, render::Color{235, 225, 170, 255},
                        shadow);
    }
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 17,
                    "arrows pick, Enter buys, 1-9 too, S sell, F repair, T talk, B closes", dim,
                    shadow);
}

// Somebody in an establishment, and what they have to say.
// The talk screen, dressed in the game's own pieces: `BACKEVT`'s marble
// side panel on the left, and the speaker's `NPC###` plate — the portraits
// are named by their `NPCdata.txt` row, 396 of the 398 shipped plates
// joining exactly (553 and 554 stand apart, unclaimed). A passer-by with
// no row keeps the panel and goes faceless, honestly.
void draw_conversation(render::SceneRenderer& scene, const image::Font& font,
                       assets::AssetCache& cache, int npc_id, const game::Conversation& talk,
                       const std::string& answer, const data::BuildingStatsEntry* shop) {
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
    const render::Color said{235, 225, 170, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;

    // Inside an establishment the room itself is the backdrop, dimmed to
    // half so the words read; in the street, the marble panel.
    const std::string_view video =
        shop != nullptr ? game::interior_video(shop->picture) : std::string_view{};
    const render::Texture& room =
        video.empty() ? cache.interior(std::string()) : cache.interior(std::string(video));
    if (!room.empty()) {
        blit(scene.framebuffer(), room, 8, 8);
        for (int y = 8; y < 352; ++y) {
            for (int x = 8; x < 468; ++x) {
                const auto i =
                    (static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4;
                pixels[i] = static_cast<std::uint8_t>(pixels[i] / 2);
                pixels[i + 1] = static_cast<std::uint8_t>(pixels[i + 1] / 2);
                pixels[i + 2] = static_cast<std::uint8_t>(pixels[i + 2] / 2);
            }
        }
    } else {
        blit(scene.framebuffer(), cache.icon("BACKEVT"), 16, 40);
    }
    // The establishment's own side panel over the room, where the
    // executable's interior table names one — its byte 0, traced.
    if (shop != nullptr) {
        if (const int panel = game::interior_panel(shop->picture); panel > 0) {
            char plate[12];
            std::snprintf(plate, sizeof(plate), "EVPAN%03d", panel);
            blit(scene.framebuffer(), cache.icon(plate), 8, 8);
        }
    }
    if (npc_id > 0 && npc_id < 1000) {
        char plate[8];
        std::snprintf(plate, sizeof(plate), "NPC%03d", npc_id);
        blit(scene.framebuffer(), cache.icon(plate), 60, 64);
    }
    game::draw_text(scene.framebuffer(), font, 28, 150, talk.who, white, shadow);

    constexpr int kTalkLeft = 190;
    int y = 44;
    if (!talk.greeting.empty()) {
        game::draw_text(scene.framebuffer(), font, kTalkLeft, y, talk.greeting, said, shadow);
        y += line * 2;
    }
    if (!talk.today.empty()) {
        game::draw_text(scene.framebuffer(), font, kTalkLeft, y, "today: " + talk.today, dim,
                        shadow);
        y += line * 2;
    }
    for (std::size_t i = 0; i < talk.topics.size(); ++i) {
        game::draw_text(scene.framebuffer(), font, kTalkLeft, y,
                        std::to_string(i + 1) + "  " + talk.topics[i], white, shadow);
        y += line;
    }
    if (!answer.empty()) {
        y += line;
        // The answers run long, so they wrap.
        std::string word;
        int x = 190;
        for (std::size_t i = 0; i <= answer.size(); ++i) {
            const char ch = i < answer.size() ? answer[i] : ' ';
            if (ch != ' ') {
                word += ch;
                continue;
            }
            const int width = font.text_width(word + " ");
            if (x + width > kWidth - 24) {
                x = 190;
                y += line;
            }
            if (y < kHeight - line * 3) {
                game::draw_text(scene.framebuffer(), font, x, y, word, said, shadow);
            }
            x += width;
            word.clear();
        }
    }
    if (!talk.approaches.empty()) {
        std::string how = "you could ";
        for (std::size_t i = 0; i < talk.approaches.size(); ++i) {
            how += (i == 0 ? "" : i + 1 == talk.approaches.size() ? " or " : ", ");
            how += talk.approaches[i];
        }
        game::draw_text(scene.framebuffer(), font, 24, kHeight - line * 2 - 8,
                        how + " them (5 beg, 6 bribe, 7 threaten)", dim, shadow);
    }
    game::draw_text(scene.framebuffer(), font, 24, kHeight - line - 8,
                    "1-3 ask about something, H hires or dismisses, T closes", dim, shadow);
}

}  // namespace starhaven::presentation
