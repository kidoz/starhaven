#ifndef STARHAVEN_PRESENTATION_VIEWS_HPP
#define STARHAVEN_PRESENTATION_VIEWS_HPP
#include "core/data/game_data.hpp"
#include "core/image/font.hpp"
#include "core/render/scene.hpp"
#include "core/world/texture_frame_table.hpp"
#include "game/combat.hpp"
#include "game/conversation.hpp"
#include "game/inspect.hpp"
#include "game/launches.hpp"
#include "game/loading_plan.hpp"
#include "game/monster_ai.hpp"
#include "game/new_game.hpp"
#include "game/save_repository.hpp"
#include "game/shop.hpp"
#include "game/travel.hpp"
#include "presentation/controls.hpp"
#include "presentation/environment.hpp"
#include "presentation/menus.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace starhaven::game {
struct GameSession;
}

namespace starhaven::presentation {
inline constexpr int kWidth = 640;
inline constexpr int kHeight = 480;
inline constexpr render::Viewport kWorldView{8, 8, 460, 344};

void draw_sky(render::SceneRenderer& scene, assets::AssetCache& cache,
              const world::MapSession& session, float level, const std::string& rolled);
void draw_outdoor(render::SceneRenderer& scene, const world::MapSession& session,
                  assets::AssetCache& cache, const render::Vec3& sun, float level = 1.0f,
                  std::uint32_t ticks = 0);
void draw_billboards(render::SceneRenderer& scene, const world::MapSession& session,
                     assets::AssetCache& cache, std::uint32_t ticks, const game::Mob& mob,
                     const render::Vec3& eye, const std::vector<std::string>& shown,
                     const std::vector<game::ActiveLaunch>& launches = {},
                     const game::Battle* battle = nullptr, SpriteLighting lighting = {},
                     std::span<const ActorPose> poses = {});
void draw_boxes(render::SceneRenderer& scene, const world::MapSession& session);
void fill_rect(render::Framebuffer& framebuffer, int x, int y, int width, int height,
               render::Color color);
void draw_border(render::Framebuffer& framebuffer, int x, int y, int width, int height,
                 render::Color color);
void blit(render::Framebuffer& fb, const render::Texture& texture, int left, int top,
          int rows = kHeight);
void draw_campaign_panel(render::Framebuffer& fb, const image::Font& font,
                         const std::vector<game::TravelRoute>& routes, bool victory,
                         std::int64_t day);
void draw_frame(render::SceneRenderer& scene, assets::AssetCache& cache);
std::vector<starhaven::data::SpellSchool> schools_known(const game::Character& who);
void draw_book(Controls& controls, int member, render::SceneRenderer& scene,
               const image::Font& font, assets::AssetCache& cache, const game::Character& who,
               const data::SpellStatsTable& spells, int school_index, int pick, int readied_id,
               int school_points);
void draw_hud_details(render::Framebuffer& fb, assets::AssetCache& cache, const image::Font& font,
                      const image::Font& numbers, const game::GameSession& live, int zoom,
                      int hovered);
void draw_status(render::Framebuffer& fb, const image::Font& font, const game::GameSession& live,
                 int x, int y, std::string_view message);
void draw_map_page(render::SceneRenderer& scene, const world::MapSession& session,
                   const render::Vec3& party, const render::Vec3& forward,
                   std::array<render::Color, 256>& tile_colors, bool& colors_ready, int eye_rank,
                   const game::Battle& battle);
void draw_quick_reference(render::SceneRenderer& scene, const image::Font& font,
                          assets::AssetCache& cache, const std::array<game::Character, 4>& party,
                          const data::DescriptionTable& stats, int gold, int food);
struct OpeningStory {
    image::Font font;
    std::vector<std::string> lines;
    std::uint64_t started = 0;
    bool skipped = false;

    void load(const std::filesystem::path& data_dir, const image::Font& fallback);
    void draw(render::Framebuffer& fb, assets::AssetCache& cache, std::uint64_t now, int focus,
              std::string_view message) const;
};

void draw_title(render::Framebuffer& fb, assets::AssetCache& cache, int focus, int phase);
void draw_game_menu(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                    const image::Font& font, const GameMenu& menu, int slot);
void draw_options(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                  const image::Font& font, int scale, bool fullscreen, bool turn_based,
                  bool always_run, bool loud_music);
void draw_panel_action(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                       const image::Font& font, int slot, std::string_view label, Command action);
void draw_sheet(Controls& controls, int member, render::SceneRenderer& scene,
                const image::Font& font, assets::AssetCache& cache, const game::Character& who,
                const data::DescriptionTable& stats, std::int64_t minute,
                const data::JournalTable& awards, const std::set<int>& earned, int page,
                const data::ItemStatsTable& items);
void draw_party_strip(render::SceneRenderer& scene, assets::AssetCache& cache,
                      const std::array<game::Character, 4>& party,
                      const std::array<bool, 4>& wincing);
void draw_creation(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const game::PartyDraft& draft, int slot, int stat,
                   const data::DescriptionTable& stats, std::string_view message, bool editing);
void draw_save_selection(Controls& controls, render::Framebuffer& fb, assets::AssetCache& cache,
                         const image::Font& font,
                         const std::array<game::SaveSlotInfo, game::kSaveSlotCount>& slots,
                         const SlotMenu& slots_view, bool title, bool saving);
void draw_loading(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                  const game::LoadingPlan& plan);
void draw_journal(render::SceneRenderer& scene, const image::Font& font,
                  const data::JournalTable& quests, const data::JournalTable& awards,
                  const std::set<int>& bits, const std::set<int>& earned,
                  const data::JournalTable& notes, const std::set<int>& collected,
                  const std::set<int>& resolved_quests, int page);
void draw_doll(render::SceneRenderer& scene, assets::AssetCache& cache,
               const data::ItemStatsTable& items, const game::Character& who);
void draw_pack(Controls& controls, int member, render::SceneRenderer& scene,
               const image::Font& font, assets::AssetCache& cache, const game::Character& who,
               const game::Pack& pack,  // NOLINT
               const data::ItemStatsTable& items, const data::StandardBonusTable& standard,
               const data::SpecialBonusTable& special, bool worn, bool trading, int cursor_x = -1,
               int cursor_y = -1, int sale_offer = -1);
image::Font load_font(const std::filesystem::path& data_dir, const char* name);
void draw_labels(render::SceneRenderer& scene, const world::MapSession& session,
                 const image::Font& font, const render::Vec3& eye);
void draw_panel(render::SceneRenderer& scene, const image::Font& font, const game::Inspected& what);
void draw_directory(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                    const world::MapSession& session, const game::GameClock& clock,
                    const data::ProfessionTextTable& trade_talk,
                    const std::vector<const data::BuildingStatsEntry*>& shops, int page);
void dress_service(render::SceneRenderer& scene, const image::Font& font, assets::AssetCache& cache,
                   const data::BuildingStatsEntry& shop, bool dim = true);
void draw_audience(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                   const std::vector<world::SessionNpc>& people, const std::string& reply);
void draw_temple(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                 assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                 const std::array<game::Character, 4>& party, int gold, const std::string& said);
void draw_bank(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
               assets::AssetCache& cache, const data::BuildingStatsEntry& shop, int gold,
               int balance, const std::string& said);
void draw_training(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                   assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                   const std::array<game::Character, 4>& party, int gold, const std::string& said);
void draw_travel(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                 assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
                 const std::vector<game::TravelRoute>& routes, int fare,
                 const game::GameClock& clock, int gold, const std::string& said);
void draw_shop(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
               assets::AssetCache& cache, const data::BuildingStatsEntry& shop,
               const std::vector<game::StockItem>& stock, const data::ItemStatsTable& items,
               int gold, const std::string& said, int pick);
void draw_conversation(Controls& controls, render::SceneRenderer& scene, const image::Font& font,
                       const image::Font& speech_font, assets::AssetCache& cache, int picture,
                       const game::Conversation& talk, const std::string& answer,
                       const data::BuildingStatsEntry* shop = nullptr, bool multiple = false,
                       std::string_view hire = {});
template <typename BoundsFn>
void draw_indoor(render::SceneRenderer& scene, const world::MapSession& session,
                 assets::AssetCache& cache, const render::Vec3& lamp, float glow,
                 const IndoorLighting* baked, BoundsFn skippable, std::uint32_t ticks = 0) {
    for (std::size_t index = 0; index < session.blv.faces.size(); ++index) {
        const auto& f = session.blv.faces[index];
        if (f.invisible() || f.vertex_count < 3) {
            continue;
        }
        if (skippable(index)) {
            continue;
        }
        const render::Vec3 n = render::normalize(render::Vec3{f.nx(), f.nz(), f.ny()});
        const float facing = std::clamp(std::abs(render::dot(n, lamp)), 0.0f, 1.0f);
        const float ambient = 0.3f + facing * (baked != nullptr ? 0.25f : 0.7f);
        const auto light_at = [&](std::size_t vertex) {
            if (baked == nullptr)
                return std::clamp(ambient * glow, 0.0f, 1.0f);
            const float light = baked->vertices[vertex];
            return std::clamp((ambient + light * 0.65f) * glow, 0.0f, 1.0f);
        };

        const render::Texture& tex = cache.bitmap(
            world::texture_frame_name(f.texture_name, session.texture_animations, ticks,
                                      (f.attributes & world::kFaceTextureAnimated) != 0));
        const float inv_w = tex.width() > 0 ? 1.0f / static_cast<float>(tex.width()) : 0.0f;
        const float inv_h = tex.height() > 0 ? 1.0f / static_cast<float>(tex.height()) : 0.0f;

        for (std::size_t k = 1; k + 1 < f.vertex_count; ++k) {
            const std::array<std::size_t, 3> idx = {0, k, k + 1};
            std::array<render::Vec3, 3> w{};
            std::array<render::Vec2, 3> uv{};
            std::array<float, 3> shades{};
            for (int c = 0; c < 3; ++c) {
                const auto id = f.vertex_ids[idx[c]];
                const auto& v = session.blv.vertices[id];
                shades[static_cast<std::size_t>(c)] = light_at(id);
                w[static_cast<std::size_t>(c)] = world::to_render_space(v.x, v.y, v.z);
                uv[static_cast<std::size_t>(c)] = {static_cast<float>(f.u[idx[c]]) * inv_w,
                                                   static_cast<float>(f.v[idx[c]]) * inv_h};
            }
            scene.draw_lit_triangle(w, uv, shades, tex, render::WrapMode::Repeat, false);
        }
    }
}

}  // namespace starhaven::presentation
#endif
