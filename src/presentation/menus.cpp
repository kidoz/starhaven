#include "presentation/views.hpp"

#include "game/text.hpp"

namespace starhaven::presentation {
namespace {
constexpr render::Color kGold{255, 219, 133, 255};
constexpr render::Color kInk{32, 21, 12, 255};
constexpr render::Color kIvory{249, 242, 216, 255};

void centered(render::Framebuffer& fb, const image::Font& font, render::Viewport area,
              std::string_view text, render::Color color = kIvory) {
    const auto label = game::fit_text(font, text, area.width - 4);
    game::draw_text(fb, font, area.center_x() - font.text_width(label) / 2,
                    area.center_y() - font.height() / 2, label, color, kInk);
}

// The controls artwork includes labels for settings that StarHaven does
// not implement. Use just its header and the slot panel's answer buttons.
void panel_piece(render::Framebuffer& fb, const render::Texture& art, render::Viewport source,
                 int x, int y) {
    if (!source.fits(art.width(), art.height()) ||
        !render::Viewport{x, y, source.width, source.height}.fits(fb.width(), fb.height()))
        return;
    for (int row = 0; row < source.height; ++row) {
        const auto src = (static_cast<std::size_t>(source.y + row) * art.width() + source.x) * 4;
        const auto dst = (static_cast<std::size_t>(y + row) * fb.width() + x) * 4;
        std::copy_n(art.pixels().subspan(src).begin(), source.width * 4,
                    fb.color().subspan(dst).begin());
    }
}

void stone(render::Framebuffer& fb, assets::AssetCache& cache) {
    fill_rect(fb, 8, 8, 460, 344, kInk);
    blit(fb, cache.icon("leather"), 8, 8);
    draw_border(fb, 18, 18, 440, 324, kGold);
    draw_border(fb, 20, 20, 436, 320, kInk);
}
}  // namespace

void OpeningStory::load(const std::filesystem::path& data_dir, const image::Font& fallback) {
    font = load_font(data_dir, "quick.fnt");
    if (font.glyph_count() == 0)
        font = fallback;
    lines.clear();
    data::TextTable table;
    if (data::load_text_table(data_dir, "intro.str", table) != data::GameDataError::None)
        return;
    // The inflated entry contains NUL-delimited paragraphs and spacer rows.
    std::string_view text = table.cell(0, 0);
    while (!text.empty() && lines.size() < 256) {
        const auto end = text.find('\0');
        const auto paragraph = data::trim(text.substr(0, end));
        if (paragraph.empty()) {
            lines.emplace_back();
        } else {
            const auto wrapped = game::wrap_text(font, data::cp1252_to_utf8(paragraph), 476, 64);
            lines.insert(lines.end(), wrapped.begin(), wrapped.end());
        }
        if (end == std::string_view::npos)
            break;
        text.remove_prefix(end + 1);
    }
}

void OpeningStory::draw(render::Framebuffer& fb, assets::AssetCache& cache, std::uint64_t now,
                        int focus, std::string_view message) const {
    const auto& background = cache.icon("Segue_bg.pcx");
    if (background.empty())
        stone(fb, cache);
    else
        blit(fb, background, 0, 0);
    const int step = font.height() + 2;
    const int distance = static_cast<int>(lines.size()) * step + 320;
    const int scroll =
        skipped || lines.empty()
            ? distance
            : static_cast<int>(std::min<std::uint64_t>((now - started) / 32, distance));
    const auto& scene = cache.icon("Seg_scrl.pcx");
    if (!scene.empty() && scene.height() >= 320) {
        const int source_y = (scene.height() - 320) * scroll / distance;
        panel_piece(fb, scene, {0, source_y, 512, 320}, 64, 104);
    }
    int y = 424 - scroll;
    for (const auto& line : lines) {
        if (y >= 424)
            break;
        if (y >= 104 && y + font.height() <= 424)
            game::draw_text(fb, font, 320 - font.text_width(line) / 2, y, line, kIvory, kInk);
        y += step;
    }
    for (int i = 0; i < 2; ++i) {
        const auto area = story_button(i);
        const auto& art = cache.icon(i == 0 ? "CREAT_DN" : "QUICK_DN");
        if (focus == i && !art.empty()) {
            blit(fb, art, area.x, area.y);
        } else if (background.empty()) {
            fill_rect(fb, area.x, area.y, area.width, area.height, kInk);
            centered(fb, font, area, i == 0 ? "Create Party" : "Quick Start");
        }
        if (focus == i)
            draw_border(fb, area.x, area.y, area.width, area.height, kGold);
    }
    if (!message.empty()) {
        fill_rect(fb, 64, 392, 512, 32, kInk);
        centered(fb, font, {64, 392, 512, 32}, message, kGold);
    }
}

void draw_title(render::Framebuffer& fb, assets::AssetCache& cache, int focus, int phase) {
    blit(fb, cache.icon("Title.pcx"), 0, 0);
    if (focus < 0 || focus >= 4)
        return;
    const auto plate = title_plate(focus);
    // The seven frame series changes the colour of the lettering.
    const std::string name = "Start0" + std::to_string(phase) + static_cast<char>('a' + focus);
    const auto& highlight = cache.icon(name);
    if (!highlight.empty())
        blit(fb, highlight, plate.x, plate.y);
    else
        draw_border(fb, plate.x, plate.y, plate.width, plate.height, kGold);
}

void draw_game_menu(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                    const image::Font& font, const GameMenu& menu, int slot) {
    const auto& background = cache.icon("Options");
    if (background.empty())
        stone(fb, cache);
    else
        blit(fb, background, 8, 8);
    if (menu.page == MenuPage::Main) {
        static constexpr std::array kHighlights{
            "Resume1", "Control1", "New1", "Load1", "Save1", "Quit1",
        };
        static constexpr std::array kLabels{
            "Resume Game", "Controls", "New Game", "Load Game", "Save Game", "Quit",
        };
        for (int i = 0; i < 6; ++i) {
            const auto bounds = menu_plate(i);
            const auto index = static_cast<std::size_t>(i);
            if (background.empty())
                centered(fb, font, bounds, kLabels[index]);
            if (menu.focus == i) {
                const auto& image = cache.icon(kHighlights[index]);
                if (image.empty())
                    draw_border(fb, bounds.x, bounds.y, bounds.width, bounds.height, kGold);
                else
                    blit(fb, image, bounds.x, bounds.y);
            }
            controls.add(bounds, {Action::Key, '1' + i});
        }
        return;
    }
    std::string prompt = "Quit the game?";
    if (menu.page == MenuPage::Overwrite)
        prompt = "Replace save in slot " + std::to_string(slot) + "?";
    else if (menu.page == MenuPage::NewGame)
        prompt = "Start a new game?";
    fill_rect(fb, 18, 154, 440, 164, kInk);
    panel_piece(fb, cache.icon("leather"), {10, 146, 440, 164}, 18, 154);
    draw_border(fb, 18, 154, 440, 164, kGold);
    blit(fb, cache.icon("DIVBAR"), 113, 166);
    centered(fb, font, {24, 173, 428, 28}, prompt, kGold);
    centered(fb, font, {24, 203, 428, 28},
             menu.page == MenuPage::Overwrite ? "The current save will be replaced."
                                              : "Unsaved progress will be lost.");
    const auto& answers = cache.icon("loadsave");
    if (answers.empty()) {
        controls.button(fb, font, {141, 254, 90, 35}, "Yes", {Action::Key, 'y'});
        controls.button(fb, font, {241, 254, 90, 35}, "No", {Action::Close});
    } else {
        panel_piece(fb, answers, {250, 289, 199, 45}, 138, 249);
        controls.add({154, 256, 65, 32}, {Action::Key, 'y'});
        controls.add({254, 256, 65, 32}, {Action::Close});
    }
}

void draw_options(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                  const image::Font& font, int scale, bool fullscreen, bool turn_based,
                  bool always_run, bool loud_music) {
    stone(fb, cache);
    const auto& header = cache.icon("controlbg");
    if (header.empty())
        centered(fb, font, {26, 31, 424, 30}, "Controls", kGold);
    else
        panel_piece(fb, header, {10, 7, 229, 42}, 124, 30);
    blit(fb, cache.icon("DIVBAR"), 113, 156);
    const auto setting = [&](int y, std::string_view name, std::string_view value) {
        game::draw_text(fb, font, 42, y, name, kIvory, kInk);
        game::draw_text(fb, font, 259, y, value, kGold, kInk);
    };
    setting(85, "Window scale", std::to_string(scale) + "x");
    setting(125, "Fullscreen  (F11)", fullscreen ? "On" : "Off");
    setting(170, "Turn-based combat", turn_based ? "On" : "Off");
    game::draw_text(fb, font, 320, 170, "Enter in game", kIvory, kInk);
    setting(207, "AlwaysRun", always_run ? "On" : "Off");
    setting(239, "LoudMusic", loud_music ? "On" : "Off");
    const auto button = [&](render::Viewport zone, std::string_view text, Command command) {
        fill_rect(fb, zone.x, zone.y, zone.width, zone.height, kInk);
        draw_border(fb, zone.x, zone.y, zone.width, zone.height, kGold);
        centered(fb, font, zone, text, kGold);
        controls.add(zone, command);
    };
    if (!fullscreen) {
        button({320, 78, 50, 30}, "-", {Action::Scale, -1});
        button({380, 78, 50, 30}, "+", {Action::Scale, 1});
    }
    button({320, 118, 110, 30}, "Toggle", {Action::Fullscreen});
    button({150, 282, 176, 36}, "Back", {Action::Close});
}

void draw_save_selection(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                         const image::Font& font,
                         const std::array<game::SaveSlotInfo, game::kSaveSlotCount>& slots,
                         const SlotMenu& slots_view, bool title, bool saving) {
    const SlotLayout layout(title);
    if (title && !cache.icon("LSAVE640.PCX").empty()) {
        blit(fb, cache.icon("LSAVE640.PCX"), 0, 0);
    } else {
        if (title)
            fill_rect(fb, 0, 0, kWidth, kHeight, kInk);
        blit(fb, cache.icon("loadsave"), layout.x, layout.y);
    }
    if (saving)
        blit(fb, cache.icon("save_up"), layout.x + 10, layout.y + 133);

    for (int i = 0; i < SlotMenu::kRows; ++i) {
        const int number = slots_view.first + i;
        const auto& slot = slots[static_cast<std::size_t>(number - 1)];
        const auto row = layout.row(i);
        const bool current = number == slots_view.selected;
        if (current)
            fill_rect(fb, row.x, row.y, row.width, row.height, {80, 46, 22, 255});
        const std::string label =
            std::to_string(number) + "  " +
            (slot.loadable() ? slot.map_name
                             : std::string(game::save_slot_status_name(slot.status)));
        game::draw_text(fb, font, row.x + 4, row.center_y() - font.height() / 2,
                        game::fit_text(font, label, row.width - 8), current ? kGold : kIvory, kInk);
        controls.add(row, {Action::Key, '0' + number});
    }
    const auto& chosen = slots[static_cast<std::size_t>(slots_view.selected - 1)];
    const auto detail = [&](int offset, std::string_view text, render::Color color) {
        centered(fb, font, {layout.x + 274, layout.y + offset, 152, 20}, text, color);
    };
    detail(154, "Slot " + std::to_string(chosen.slot), kGold);
    if (slots_view.message.empty() && chosen.loadable()) {
        detail(191, chosen.map_name, kIvory);
        detail(219, "Day " + std::to_string(chosen.day), kIvory);
    } else {
        const auto& message = slots_view.message.empty() ? chosen.message : slots_view.message;
        int offset = 182;
        for (const auto& line : game::wrap_text(font, message, 146, 3)) {
            detail(offset, line, kIvory);
            offset += 19;
        }
        if (chosen.status == game::SaveSlotStatus::MissingMap)
            detail(240, chosen.map_file, kGold);
    }
    controls.add(layout.up(), {Action::Previous});
    controls.add(layout.down(), {Action::Next});
    controls.add(layout.accept(), {Action::Confirm});
    controls.add(layout.cancel(), {Action::Close});
}
}  // namespace starhaven::presentation
