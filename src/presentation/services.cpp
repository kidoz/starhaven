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

namespace {
constexpr render::Color kGold{255, 224, 145, 255}, kWhite{255, 249, 228, 255},
    kShadow{0, 0, 0, 255};

void center(render::Framebuffer& fb, const image::Font& font, int x, int y, int width,
            std::string_view text, render::Color color = kGold) {
    const auto line = game::fit_text(font, text, width);
    game::draw_text(fb, font, x - font.text_width(line) / 2, y, line, color, kShadow);
}

void face(render::Framebuffer& fb, assets::AssetCache& cache, int id, int x, int y) {
    if (id <= 0 || id >= 1000)
        return;
    blit(fb, cache.icon("NPC" + std::to_string(1000 + id).substr(1)), x - 31, y);
}

void side_panel(render::Framebuffer& fb, assets::AssetCache& cache, int picture) {
    blit(fb, cache.icon("BACKDOLL"), 467, 0);
    const int panel = game::interior_panel(picture);
    const auto& art = cache.icon("EVPAN" + std::to_string(1000 + panel).substr(1));
    if (art.empty())
        blit(fb, cache.icon("BACKEVT"), 479, 2);
    else
        blit(fb, art, 479, 0);
}

void speech(render::Framebuffer& fb, assets::AssetCache& cache, const image::Font& font,
            std::string_view text) {
    if (text.empty())
        return;
    const int line = font.height() + 2;
    const auto lines = game::wrap_text(font, text, 428, 316 / line);
    const int height = static_cast<int>(lines.size()) * line + 20;
    const int top = kWorldView.bottom() - height;
    blit(fb, cache.icon("leather"), 8, top, height);
    draw_border(fb, 9, top + 1, 458, height - 2, {184, 159, 108, 255});
    int y = top + 10;
    for (const auto& row : lines) {
        game::draw_text(fb, font, 24, y, row, kWhite, kShadow);
        y += line;
    }
}
}  // namespace

void dress_service(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                   const data::BuildingStatsEntry& shop, bool dim) {
    auto& fb = scene.framebuffer();
    side_panel(fb, cache, shop.picture);
    const auto& room = cache.interior(std::string(game::interior_video(shop.picture)));
    blit(fb, room.empty() ? cache.icon("leather") : room, 8, 8);
    if (dim) {
        const auto pixels = fb.color();
        for (int y = 8; y < 352; ++y)
            for (int x = 8; x < 468; ++x) {
                const auto i = static_cast<std::size_t>(y * kWidth + x) * 4;
                for (std::size_t c = 0; c < 3; ++c)
                    pixels[i + c] /= 2;
            }
        if (!shop.proprietor.empty()) {
            face(fb, cache, game::proprietor_picture(shop.picture), 555, 32);
            center(fb, font, 555, 113, 139, data::cp1252_to_utf8(shop.proprietor));
            center(fb, font, 555, 135, 139, data::cp1252_to_utf8(shop.title), kWhite);
        }
    }
    center(fb, font, 237, 354, 444, data::cp1252_to_utf8(shop.name));
}

void draw_audience(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                   const std::vector<world::SessionNpc>& people, const std::string& reply) {
    dress_service(scene, font, cache, shop, false);
    auto& fb = scene.framebuffer();
    const int line = font.height() + 2;
    int y = 16;
    const bool tavern = shop.type == "Tavern";
    if (tavern) {
        face(fb, cache, game::proprietor_picture(shop.picture), 555, y);
        y += 74;
        center(fb, font, 555, y, 138, data::cp1252_to_utf8(shop.proprietor + ", " + shop.title));
        y += line + 6;
        int choice = 0;
        for (const auto& offer : game::tavern_offers(shop)) {
            const auto price = std::to_string(offer.price) + "g";
            game::draw_text(fb, font, 490, y, offer.name, kWhite, kShadow);
            game::draw_text(fb, font, 621 - font.text_width(price), y, price, kGold, kShadow);
            controls.add({486, y, 138, line}, {Action::Key, '1' + choice++});
            y += line;
        }
        y += 10;
        speech(fb, cache, font, reply);
    } else {
        for (const auto& row : game::wrap_text(font, data::cp1252_to_utf8(shop.name), 138, 3)) {
            center(fb, font, 555, y, 138, row);
            y += line;
        }
        y += 10;
    }
    const int columns = tavern || people.size() > 2 ? 2 : 1;
    const int width = columns == 1 ? 140 : 70;
    int index = 0;
    for (const auto& person : people) {
        const int x = columns == 1 ? 555 : 520 + 70 * (index % 2);
        const int top = y + (index / columns) * (78 + line * 2);
        if (top + 74 + line > 346)
            break;
        face(fb, cache, person.picture, x, top);
        int label_y = top + 74;
        for (const auto& row : game::wrap_text(font, person.name, width, 2)) {
            center(fb, font, x, label_y, width, row, kWhite);
            label_y += line;
        }
        controls.add({x - width / 2, top, width, label_y - top}, {Action::Speaker, index++});
    }
}

void draw_temple(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                 assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                 const std::array<game::Character, 4>& party, int gold, const std::string& said) {
    if (font.glyph_count() == 0) {
        return;
    }
    dress_service(scene, font, cache, shop);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{244, 224, 172, 255};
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
    for (const auto& part : game::wrap_text(font, terms, 426, 4)) {
        game::draw_text(scene.framebuffer(), font, 26, y, part, dim, shadow);
        y += line;
    }
    y += line * 2;
    for (int row = 0; row < 4; ++row)
        controls.add({22, y + row * line, 435, line}, {Action::Key, '1' + row});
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
        game::draw_text(scene.framebuffer(), font, 26, y, text, needs ? white : dim, shadow);
        y += line;
    }
    speech(scene.framebuffer(), cache, font, said);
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
    const render::Color dim{244, 224, 172, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    game::draw_text(scene.framebuffer(), font, 26, y,
                    "you carry " + std::to_string(gold) + " gold; the vault holds " +
                        std::to_string(balance),
                    dim, shadow);
    y += line * 2;
    for (int row = 0; row < 4; ++row)
        controls.add({22, y + row * line, 435, line}, {Action::Key, '1' + row});
    game::draw_text(scene.framebuffer(), font, 26, y, "1  deposit 100", white, shadow);
    y += line;
    game::draw_text(scene.framebuffer(), font, 26, y, "2  deposit all", white, shadow);
    y += line;
    game::draw_text(scene.framebuffer(), font, 26, y, "3  withdraw 100", white, shadow);
    y += line;
    game::draw_text(scene.framebuffer(), font, 26, y, "4  withdraw all", white, shadow);
    speech(scene.framebuffer(), cache, font, said);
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
    const render::Color dim{244, 224, 172, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    std::string ceiling = "you have " + std::to_string(gold) + " gold";
    if (const int top = game::max_level_of(shop); top > 0) {
        ceiling += "; this hall trains to level " + std::to_string(top);
    }
    game::draw_text(scene.framebuffer(), font, 26, y, ceiling, dim, shadow);
    y += line * 2;
    for (int row = 0; row < 4; ++row)
        controls.add({22, y + row * line, 435, line}, {Action::Key, '1' + row});

    for (std::size_t i = 0; i < party.size(); ++i) {
        const auto& who = party[i];
        const game::TrainingOffer offer = game::training_offer(shop, who);
        std::string text =
            std::to_string(i + 1) + "  " + who.name + " - level " + std::to_string(who.level);
        bool ready = false;
        if (offer.to_level == 0) {
            text += ", beyond this hall";
        } else if (offer.experience_needed > 0) {
            text += ", " + std::to_string(offer.experience_needed) + " XP to level " +
                    std::to_string(offer.to_level);
        } else {
            text += ", ready for level " + std::to_string(offer.to_level) + " - " +
                    std::to_string(offer.cost) + " gold";
            ready = offer.cost <= gold;
        }
        game::draw_text(scene.framebuffer(), font, 26, y, game::fit_text(font, text, 427),
                        ready ? white : dim, shadow);
        y += line;
    }
    speech(scene.framebuffer(), cache, font, said);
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
    const render::Color dim{244, 224, 172, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    int y = 44;
    game::draw_text(scene.framebuffer(), font, 26, y,
                    "you have " + std::to_string(gold) + " gold; today is " +
                        std::string(clock.weekday()),
                    dim, shadow);
    y += line * 2;
    for (int row = 0; row < std::min(9, static_cast<int>(routes.size())); ++row)
        controls.add({22, y + row * line, 435, line}, {Action::Key, '1' + row});

    static constexpr std::array<std::string_view, 7> kShortDays{"Su", "M", "Tu", "W",
                                                                "Th", "F", "Sa"};
    for (std::size_t i = 0; i < routes.size(); ++i) {
        const auto& route = routes[i];
        std::string text = std::to_string(i + 1) + "  " + route.destination + "  - leaves";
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
        game::draw_text(scene.framebuffer(), font, 26, y, game::fit_text(font, text, 427),
                        route.leaves_on(clock.day()) && fare <= gold ? white : dim, shadow);
        y += line;
    }
    if (routes.empty()) {
        game::draw_text(scene.framebuffer(), font, 26, y, "No rides leave from here.", dim, shadow);
    }
    speech(scene.framebuffer(), cache, font, said);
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
    dress_service(scene, font, cache, shop, false);
    const auto& shelf = cache.icon(shop.type == "Weapon Shop"     ? "WEPNTABL"
                                   : shop.type == "Armor Shop"    ? "ARMORY"
                                   : shop.type == "General Store" ? "GENSHELF"
                                                                  : "MAGSHELF");
    blit(scene.framebuffer(), shelf, 8, 8);
    const render::Color white{230, 230, 230, 255};
    const render::Color dim{165, 165, 165, 255};
    const render::Color shadow{0, 0, 0, 255};
    const int line = font.height() + 2;
    const render::Color mark{244, 210, 137, 255};
    center(scene.framebuffer(), font, 555, 22, 138, data::cp1252_to_utf8(shop.proprietor));
    // Keep prices in their own column so tall weapons never obscure them.
    const std::size_t shown = std::min<std::size_t>(stock.size(), 9);
    const int pitch = shown > 0 ? 420 / static_cast<int>(shown) : 0;
    for (std::size_t i = 0; i < shown; ++i) {
        const auto* row = items.at(static_cast<std::size_t>(stock[i].item_id));
        if (row == nullptr) {
            continue;
        }
        const int cx = 28 + static_cast<int>(i) * pitch;
        const auto& picture = cache.icon(row->picture);
        if (!picture.empty()) {
            const int x = cx + (pitch - picture.width()) / 2;
            const int y = std::max(9, 176 - picture.height() / 2);
            blit(scene.framebuffer(), picture, x, y, 352 - y);
        }
        const int price_y = 62 + static_cast<int>(i) * (line + 10);
        controls.add({cx, 10, pitch, 340}, {Action::Stock, static_cast<int>(i)});
        controls.add({480, price_y - 3, 148, line + 5}, {Action::Stock, static_cast<int>(i)});
        game::draw_text(scene.framebuffer(), font, 489, price_y,
                        std::to_string(i + 1) + "    " + std::to_string(stock[i].price) + "g",
                        stock[i].price <= gold ? white : dim, shadow);
        if (static_cast<int>(i) == pick) {
            draw_border(scene.framebuffer(), cx, 10, pitch, 340, mark);
            draw_border(scene.framebuffer(), 480, price_y - 3, 148, line + 5, mark);
        }
    }
    std::string message = said;
    if (message.empty() && pick >= 0 && std::cmp_less(pick, shown)) {
        const auto& selected = stock[static_cast<std::size_t>(pick)];
        if (const auto* row = items.at(static_cast<std::size_t>(selected.item_id)))
            message =
                data::cp1252_to_utf8(row->name) + "   " + std::to_string(selected.price) + " gold";
    }
    if (message.empty() && stock.empty())
        message = "The shelves are bare.";
    if (!message.empty()) {
        blit(scene.framebuffer(), cache.icon("FOOTER"), kHudStrip.x, kHudStrip.y);
        center(scene.framebuffer(), font, 237, 354, 444, message);
    }
}

void draw_conversation(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                       const image::Font& speech_font, assets::AssetCache& cache, int picture,
                       const game::Conversation& talk, const std::string& answer,
                       const data::BuildingStatsEntry* shop, bool multiple, std::string_view hire) {
    auto& fb = scene.framebuffer();
    if (shop != nullptr)
        dress_service(scene, font, cache, *shop, false);
    else
        side_panel(fb, cache, 0);
    if (picture > 0)
        face(fb, cache, picture, 555, 17);
    if (multiple) {
        blit(fb, cache.icon("NPC_LUP"), 493, 43);
        blit(fb, cache.icon("NPC_RUP"), 602, 43);
        controls.add({485, 33, 33, 43}, {Action::Previous});
        controls.add({591, 33, 33, 43}, {Action::Next});
    }
    int y = picture > 0 ? 96 : 32;
    const int line = font.height() + 2;
    for (const auto& row : game::wrap_text(font, talk.who, 138, 3)) {
        center(fb, font, 555, y, 138, row);
        y += line;
    }
    y += 10;
    for (std::size_t i = 0; i < talk.topics.size(); ++i) {
        const int top = y;
        for (const auto& row : game::wrap_text(font, talk.topics[i], 136, 2)) {
            center(fb, font, 555, y, 136, row, kWhite);
            y += line;
        }
        controls.add({485, top, 139, y - top + 4}, {Action::Key, '1' + static_cast<int>(i)});
        y += 6;
    }
    if (!hire.empty()) {
        center(fb, font, 555, y, 138, hire, kGold);
        controls.add({485, y, 139, line}, {Action::Key, 'h'});
    }
    speech(fb, cache, speech_font, answer.empty() ? talk.greeting : answer);
    blit(fb, cache.icon("FOOTER"), kHudStrip.x, kHudStrip.y);
    center(fb, font, 237, 354, 444, talk.today.empty() ? talk.who : talk.today);
    draw_panel_action(controls, fb, cache, font, 0, "Back", {Action::Close});
    if (!talk.approaches.empty()) {
        draw_panel_action(controls, fb, cache, font, 1, "Beg", {Action::Key, '5'});
        draw_panel_action(controls, fb, cache, font, 2, "Bribe", {Action::Key, '6'});
        draw_panel_action(controls, fb, cache, font, 3, "Threaten", {Action::Key, '7'});
    }
    if (shop != nullptr)
        draw_panel_action(controls, fb, cache, font, 4, "Leave", {Action::Key, 'b'});
}

}  // namespace starhaven::presentation
