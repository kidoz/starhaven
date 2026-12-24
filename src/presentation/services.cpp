#include <utility>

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

// Keep names and controls below the animated room, away from service actions.
void dress_service(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                   const data::BuildingStatsEntry& shop, bool dim) {
    auto& fb = scene.framebuffer();
    fill_rect(fb, 0, 0, kWidth, kHeight, {19, 30, 46, 255});
    const auto video = game::interior_video(shop.picture);
    const auto& room = cache.interior(std::string(video));
    if (!room.empty()) {
        blit(fb, room, kWorldView.x, kWorldView.y);
        if (dim) {
            const auto pixels = fb.color();
            for (int y = kWorldView.y; y < kWorldView.bottom(); ++y) {
                for (int x = kWorldView.x; x < kWorldView.right(); ++x) {
                    const auto i = static_cast<std::size_t>(y * kWidth + x) * 4;
                    for (std::size_t c = 0; c < 3; ++c)
                        pixels[i + c] /= 2;
                }
            }
        }
    } else {
        blit(fb, cache.icon("BACKEVT"), 16, 40);
    }
    draw_border(fb, 7, 7, 462, 346, {107, 94, 73, 255});
    const render::Color shadow{0, 0, 0, 255};
    game::draw_text(fb, font, 20, 367, game::fit_text(font, data::cp1252_to_utf8(shop.name), 600),
                    {244, 210, 137, 255}, shadow);
    const auto proprietor = data::cp1252_to_utf8(shop.proprietor);
    game::draw_text(
        fb, font, 20, 392,
        game::fit_text(font, shop.type + (proprietor.empty() ? "" : "    " + proprietor), 600),
        {189, 197, 202, 255}, shadow);
    fill_rect(fb, 0, kHeight - 26, kWidth, 26, {10, 18, 30, 255});
    fill_rect(fb, 0, kHeight - 26, kWidth, 1, {107, 94, 73, 255});
}

void draw_audience(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                   const std::vector<world::SessionNpc>& people) {
    dress_service(scene, font, cache, shop, false);
    auto& fb = scene.framebuffer();
    const render::Color shadow{0, 0, 0, 255};
    const render::Color gold{244, 210, 137, 255};
    int y = 24;
    if (!people.empty()) {
        game::draw_text(fb, font, 483, y, "Present", gold, shadow);
        y += 32;
        int speaker = 0;
        for (const auto& person : people) {
            const int top = y;
            if (y + 2 * font.height() + 4 > 350)
                break;
            for (const auto& name : game::wrap_text(font, person.name, 145, 2)) {
                game::draw_text(fb, font, 483, y, name, {230, 230, 230, 255}, shadow);
                y += font.height() + 2;
            }
            controls.add({480, top, 153, y - top + 6}, {Action::Speaker, speaker++});
            y += 8;
        }
    }
    std::string_view hint = "B    Leave";
    if (people.size() == 1)
        hint = "T    Talk       B    Leave";
    else if (people.size() > 1)
        hint = "T    Talk       Left / Right    Change speaker in conversation       B    Leave";
    game::draw_text(fb, font, 12, kHeight - 21, hint, gold, shadow);
}

void draw_temple(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                 assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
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
    for (int row = 0; row < 4; ++row)
        controls.add({184, y + row * line, 448, line}, {Action::Key, '1' + row});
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
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 21,
                    "1-4 heal a character, 5 donate, T talk, B closes", dim, shadow);
}

// A bank's counter: the balance, and the sheet's own two verbs.
void draw_bank(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
               assets::AssetCache& cache, const data::BuildingStatsEntry& shop, int gold,
               int balance, const std::string& said) {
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
    for (int row = 0; row < 4; ++row)
        controls.add({184, y + row * line, 448, line}, {Action::Key, '1' + row});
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
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 21,
                    "T talk to whoever is here, B closes", dim, shadow);
}

// A training hall's counter: who can train, to what, and for how much.
void draw_training(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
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
    for (int row = 0; row < 4; ++row)
        controls.add({184, y + row * line, 448, line}, {Action::Key, '1' + row});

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
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 21,
                    "1-4 train a character, T talk to whoever is here, B closes", dim, shadow);
}

// A travel counter: where the rides go, when they leave, and the fare.
void draw_travel(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                 assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                 const std::vector<game::TravelRoute>& routes, int fare,
                 const game::GameClock& clock, int gold, const std::string& said) {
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
    for (int row = 0; row < std::min(9, static_cast<int>(routes.size())); ++row)
        controls.add({184, y + row * line, 448, line}, {Action::Key, '1' + row});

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
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 21,
                    "1-3 ride, T talk to whoever is here, B closes", dim, shadow);
}

// A shop's counter: what it has, what it wants for it, and what the
// shopkeeper says about the state of your purse.
void draw_shop(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
               assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
               const std::vector<game::StockItem>& stock, const data::ItemStatsTable& items,
               int gold, const std::string& said, int pick) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);

    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    const render::Color mark{244, 210, 137, 255};
    game::draw_text(scene.framebuffer(), font, 483, 22, std::to_string(gold) + " gold", mark,
                    shadow);
    // Keep prices in their own column so tall weapons never obscure them.
    const std::size_t shown = std::min<std::size_t>(stock.size(), 9);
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
        const int price_y = 62 + static_cast<int>(i) * (line + 10);
        controls.add({cx - 4, 56, pitch, 296}, {Action::Stock, static_cast<int>(i)});
        controls.add({480, price_y - 3, 148, line + 5}, {Action::Stock, static_cast<int>(i)});
        game::draw_text(scene.framebuffer(), font, 489, price_y,
                        std::to_string(i + 1) + "    " + std::to_string(stock[i].price) + "g",
                        stock[i].price <= gold ? white : dim, shadow);
        if (static_cast<int>(i) == pick) {
            draw_border(scene.framebuffer(), cx - 4, 56, pitch, 296, mark);
            draw_border(scene.framebuffer(), 480, price_y - 3, 148, line + 5, mark);
        }
    }
    if (said.empty() && pick >= 0 && std::cmp_less(pick, shown)) {
        if (const auto* row =
                items.at(static_cast<std::size_t>(stock[static_cast<std::size_t>(pick)].item_id));
            row != nullptr) {
            game::draw_text(scene.framebuffer(), font, 20, 421,
                            data::cp1252_to_utf8(row->name) + "  " +
                                std::to_string(stock[static_cast<std::size_t>(pick)].price) +
                                " gold",
                            white, shadow);
        }
    }
    if (stock.empty() && said.empty()) {
        game::draw_text(scene.framebuffer(), font, 20, 421, "The shelves are bare.", dim, shadow);
    }

    // The shopkeeper's own words, from Merchant.txt.
    if (!said.empty()) {
        game::draw_text(scene.framebuffer(), font, 20, 421, game::fit_text(font, said, 600),
                        render::Color{235, 225, 170, 255}, shadow);
    }
    game::draw_text(scene.framebuffer(), font, 12, kHeight - 21,
                    "Arrows Select   Enter Buy   1-9 Buy   S Sell   F Repair   T Talk   B Leave",
                    dim, shadow);
}

// Somebody in an establishment, and what they have to say.
// The talk screen, dressed in the game's own pieces: `BACKEVT`'s marble
// side panel on the left, and the speaker's `NPC###` plate — the portraits
// are named by their `NPCdata.txt` row, 396 of the 398 shipped plates
// joining exactly (553 and 554 stand apart, unclaimed). A passer-by with
// no row keeps the panel and goes faceless, honestly.
void draw_conversation(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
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
    int name_y = 150;
    for (const auto& row : game::wrap_text(font, talk.who, 148, 4)) {
        game::draw_text(scene.framebuffer(), font, 24, name_y, row, white, shadow);
        name_y += line;
    }
    constexpr int kTalkLeft = 190;
    int y = 44;
    const auto block = [&](std::string_view text, int rows, render::Color color) {
        for (const auto& row : game::wrap_text(font, text, kWidth - kTalkLeft - 24,
                                               std::min(rows, (414 - y) / line))) {
            game::draw_text(scene.framebuffer(), font, kTalkLeft, y, row, color, shadow);
            y += line;
        }
    };
    if (!talk.greeting.empty()) {
        block(talk.greeting, 3, said);
        y += 5;
    }
    if (!talk.today.empty()) {
        block("Today: " + talk.today, 2, dim);
        y += 5;
    }
    for (std::size_t i = 0; i < talk.topics.size(); ++i) {
        const int top = y;
        block(std::to_string(i + 1) + "  " + talk.topics[i], 2, white);
        controls.add({kTalkLeft, top, 426, y - top}, {Action::Key, '1' + static_cast<int>(i)});
    }
    if (!answer.empty()) {
        y += line;
        block(answer, kHeight / line, said);
    }
    if (!talk.approaches.empty()) {
        controls.button(scene.framebuffer(), font, {18, 418, 100, 26}, "5 Beg", {Action::Key, '5'});
        controls.button(scene.framebuffer(), font, {124, 418, 100, 26}, "6 Bribe",
                        {Action::Key, '6'});
        controls.button(scene.framebuffer(), font, {230, 418, 136, 26}, "7 Threaten",
                        {Action::Key, '7'});
    }
    controls.button(scene.framebuffer(), font, {18, 448, 206, 27}, "H Hire / Dismiss",
                    {Action::Key, 'h'});
    if (shop != nullptr) {
        controls.button(scene.framebuffer(), font, {230, 448, 116, 27}, "< Previous",
                        {Action::Previous});
        controls.button(scene.framebuffer(), font, {352, 448, 112, 27}, "Next >", {Action::Next});
    }
    controls.button(scene.framebuffer(), font, {470, 448, 152, 27}, "T Close", {Action::Close});
}

}  // namespace starhaven::presentation
