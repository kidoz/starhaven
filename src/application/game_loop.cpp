#include "application/game_loop.hpp"
#include "application/input_router.hpp"
#include "presentation/views.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "config.h"
#include "core/assets/asset_cache.hpp"
#include "core/data/game_data.hpp"
#include "core/data/monster_stats.hpp"
#include "core/image/bitmap.hpp"
#include "core/image/font.hpp"
#include "core/lod/lod_archive.hpp"
#include "core/platform/game_install.hpp"
#include "core/platform/paths.hpp"
#include "core/render/scene.hpp"
#include "core/video/smacker.hpp"
#include "core/world/map_session.hpp"
#include "core/world/monster_spawn.hpp"
#include "core/world/texture_frame_table.hpp"
#include "game/ambient_mixer.hpp"
#include "game/body_magic.hpp"
#include "game/buffs.hpp"
#include "game/clock.hpp"
#include "game/combat.hpp"
#include "game/completion.hpp"
#include "game/conversation.hpp"
#include "game/daylight.hpp"
#include "game/enchant.hpp"
#include "game/equipment.hpp"
#include "game/fire_dark.hpp"
#include "game/game_session.hpp"
#include "game/hire.hpp"
#include "game/inspect.hpp"
#include "game/install_prompt.hpp"
#include "game/interiors.hpp"
#include "game/inventory.hpp"
#include "game/launches.hpp"
#include "game/loading_plan.hpp"
#include "game/map_memory.hpp"
#include "game/monster_ai.hpp"
#include "game/music_player.hpp"
#include "game/new_game.hpp"
#include "game/party.hpp"
#include "game/party_event.hpp"
#include "game/player.hpp"
#include "game/promotion.hpp"
#include "game/rest.hpp"
#include "game/save.hpp"
#include "game/save_repository.hpp"
#include "game/script_faces.hpp"
#include "game/script_loot.hpp"
#include "game/script_message_view.hpp"
#include "game/script_object_effects.hpp"
#include "game/script_walk.hpp"
#include "game/shop.hpp"
#include "game/skills.hpp"
#include "game/special_stats.hpp"
#include "game/spell_damage.hpp"
#include "game/spell_switch.hpp"
#include "game/spirit_mind_light.hpp"
#include "game/sprites.hpp"
#include "game/startup_flow.hpp"
#include "game/startup_media.hpp"
#include "game/startup_media_player.hpp"
#include "game/temple.hpp"
#include "game/text.hpp"
#include "game/training.hpp"
#include "game/traps.hpp"
#include "game/travel.hpp"
#include "game/weather.hpp"

namespace starhaven::application {
using namespace presentation;
namespace {
void print_usage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " [<map>] [options]\n"
              << "\n"
              << "Renders one map from your own legal game install as a\n"
              << "walkable 3D world. `map` is a Games.lod entry such as\n"
              << "OutA1.Odm or D01.blv.\n"
              << "\n"
              << "Controls:\n"
              << "  Arrows     walk forward/back and turn left/right. Ctrl sidesteps\n"
              << "  PgUp/PgDn  look up/down. Home levels the view\n"
              << "  Ins/Del    descend/ascend while flying\n"
              << "  Shift      switch between walking and running\n"
              << "  Mouse      click to interact or attack. Hold right to inspect\n"
              << "  F2         toggle mouse look with W/A/S/D movement\n"
              << "  G          travel to an adjacent outdoor region\n"
              << "  T          talk at a counter, Left/Right change speaker, B leaves\n"
              << "  Tab        list the establishments on this map\n"
              << "  Portrait   open a character sheet. 1-4 choose a character\n"
              << "  I          open a pack. Click an item in the world to pick it up\n"
              << "  E/U        in a pack: equip or use the selected item\n"
              << "  M          in a pack: mix the selected potion with another\n"
              << "  X          read the first spell scroll at what you aim at\n"
              << "  C or B     open the spell book. Enter readies a spell\n"
              << "             (--map opens the maps page, --title the title screen;\n"
              << "              --scale N sizes the window, default 2)\n"
              << "  F11        fullscreen on and off\n"
              << "  M/Q/N/Z    map, quests, notes and quick reference\n"
              << "  A/S        attack or cast a readied spell in pointer mode\n"
              << "  H          cast the readied spell, else the best heal or smite\n"
              << "  Space      interact, strike, or recover for one turn\n"
              << "  Enter      toggle turn-based combat, period waits one turn\n"
              << "  R          make camp: rest and heal, sleep to dawn, or wait\n"
              << "  F5/F9      save / load the current slot; F6 turns to the next\n"
              << "  Tab then 1-9  trade with an establishment on this map\n"
              << "  Esc        close the current panel, or open the game menu\n"
              << "\n"
              << "  --maps              list the maps and exit\n"
              << "  --game-dir DIR      use this legal MM6 installation\n"
              << "  --pos X,Y,Z         start position (renderer axes, Y up)\n"
              << "  --look YAW,PITCH    start orientation in degrees\n"
              << "  --click X,Y         click a logical pixel during a screenshot (repeatable)\n"
              << "  --screenshot FILE   render one frame to a PPM and exit\n"
              << "  --bench N           render N frames, report timings, and exit\n"
              << "  --boxes             overlay model bounding boxes\n"
              << "  --labels            name the monsters and loot in the world\n"
              << "  --sheet N           open character N's sheet (1-4)\n"
              << "  --pack N            open character N's inventory (1-4)\n"
              << "  --time HOUR         start at this hour of day (0-23)\n"
              << "  --create            shape the party before the world starts\n"
              << "  --book              open the spellbook\n"
              << "  --shop N            open the Nth establishment's counter\n"
              << "  --fly               disable gravity and collision\n"
              << "  --walk N            use map event N on startup (research)\n"
              << "  --smoke-new         run the acceptance journey (new game)\n"
              << "  --smoke-load        run the acceptance journey (load slot 1)\n"
              << "  --smoke-event N     use map event N during --smoke-new\n"
              << "  --no-music          do not play the map's music track\n"
              << "  --no-movies         go directly to the title screen\n"
              << "\n"
              << "Choose the install in the app, pass --game-dir, or set "
              << platform::kInstallEnvVar << ".\n";
}

// Every map the design table lists, which is exactly the set Games.lod ships
// (see docs/formats/text-tables.md).
int list_maps(const std::filesystem::path& data_dir) {
    data::MapStatsTable maps;
    if (data::load_map_stats(data_dir, maps) != data::GameDataError::None) {
        std::cerr << "error: could not read MapStats.txt\n";
        return 1;
    }
    std::cout << maps.size() << " maps\n";
    for (const auto& m : maps.entries()) {
        std::cout << "  " << m.file_name << "\t" << data::cp1252_to_utf8(m.name) << "\n";
    }
    return 0;
}

struct GameDisplay {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;

    bool initialized = false;
    GameDisplay() = default;
    GameDisplay(const GameDisplay&) = delete;
    GameDisplay& operator=(const GameDisplay&) = delete;
    ~GameDisplay() {
        if (renderer != nullptr)
            SDL_DestroyRenderer(renderer);
        if (window != nullptr)
            SDL_DestroyWindow(window);
        if (initialized)
            SDL_Quit();
    }
    bool open(int scale) {
        initialized = SDL_Init(SDL_INIT_VIDEO);
        if (!initialized)
            return false;
        window =
            SDL_CreateWindow("StarHaven", kWidth * scale, kHeight * scale, SDL_WINDOW_RESIZABLE);
        if (window == nullptr)
            return false;
        SDL_SetWindowMinimumSize(window, kWidth, kHeight);
        renderer = SDL_CreateRenderer(window, nullptr);
        return renderer != nullptr &&
               SDL_SetRenderLogicalPresentation(renderer, kWidth, kHeight,
                                                SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    }
};

}  // namespace

int run(int argc, char** argv) {
    std::string map_name;
    std::string screenshot;
    std::vector<std::pair<int, int>> capture_clicks;
    int open_sheet = 0;           // 1-4 to start with that character's sheet open
    int open_pack = 0;            // and the same for the inventory
    int start_hour = -1;          // --time, for looking at the world at a given hour
    int start_shop = 0;           // --shop, to open a counter straight away
    int walk_on_start = -1;       // a map event to use on startup, for reproducing traps
    int smoke_mode = 0;           // --smoke-new / --smoke-load: the acceptance journey
    int smoke_event = -1;         // --smoke-event N: one map event to use during the run
    bool force_create = false;    // --create: the party door, even under --screenshot
    bool start_journal = false;   // --journal: open the journal at once
    bool start_book = false;      // --book: open the spell book at once
    bool start_map = false;       // --map: open the maps page at once
    bool start_title = false;     // --title: hold the title screen for a capture
    bool start_rest = false;      // --rest: open the campfire for a capture
    bool start_quickref = false;  // --quickref: open the party at a glance
    int window_scale = 2;         // --scale N: the window's integer multiple
    bool fullscreen = false;      // F11 flips it
    bool start_eye = false;       // --eye: Wizard Eye lit at master, for reproducing
    int ask_event = -1;           // the event whose question awaits an answer
    game::WalkOutcome::Ask ask_pending;
    std::optional<game::ScriptContinuation> ask_context;
    std::string ask_typed;
    game::ScriptMessage script_message;
    std::optional<game::ScriptContinuation> queued_script;
    bool show_boxes = false;
    bool fly = false;
    bool music_wanted = true;
    bool movies_wanted = true;
    bool list_only = false;
    bool show_labels = false;
    bool show_directory = false;
    int directory_page = 0;
    bool show_victory = false;
    std::vector<game::TravelRoute> overland;
    int bench_frames = 0;
    bool have_pos = false;
    std::optional<std::filesystem::path> command_line_install;
    game::GameSession live;
    auto& camera = live.camera;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--maps") {
            list_only = true;
        } else if (a == "--game-dir" && i + 1 < argc) {
            command_line_install = std::filesystem::path{argv[++i]};
        } else if (a == "--bench" && i + 1 < argc) {
            bench_frames = std::atoi(argv[++i]);
        } else if (a == "--sheet" && i + 1 < argc) {
            open_sheet = std::atoi(argv[++i]);
        } else if (a == "--pack" && i + 1 < argc) {
            open_pack = std::atoi(argv[++i]);
        } else if (a == "--time" && i + 1 < argc) {
            start_hour = std::atoi(argv[++i]);
        } else if (a == "--shop" && i + 1 < argc) {
            start_shop = std::atoi(argv[++i]);
        } else if (a == "--walk" && i + 1 < argc) {
            walk_on_start = std::atoi(argv[++i]);
        } else if (a == "--smoke-new") {
            smoke_mode = 1;
        } else if (a == "--smoke-load") {
            smoke_mode = 2;
        } else if (a == "--smoke-event" && i + 1 < argc) {
            smoke_event = std::atoi(argv[++i]);
        } else if (a == "--create") {
            force_create = true;
        } else if (a == "--journal") {
            start_journal = true;
        } else if (a == "--book") {
            start_book = true;
        } else if (a == "--map") {
            start_map = true;
        } else if (a == "--title") {
            start_title = true;
        } else if (a == "--rest") {
            start_rest = true;
        } else if (a == "--quickref") {
            start_quickref = true;
        } else if (a == "--scale" && i + 1 < argc) {
            window_scale = std::clamp(std::atoi(argv[++i]), 1, 6);
        } else if (a == "--eye") {
            start_eye = true;
        } else if (a == "--click" && i + 1 < argc) {
            int x = 0;
            int y = 0;
            const std::string_view point = argv[++i];
            const auto* begin = point.data();
            const auto* end = begin + point.size();
            const auto column = std::from_chars(begin, end, x);
            if (column.ec != std::errc{} || column.ptr == end || *column.ptr != ',' || x < 0 ||
                x >= kWidth)
                return 2;
            const auto row = std::from_chars(column.ptr + 1, end, y);
            if (row.ec != std::errc{} || row.ptr != end || y < 0 || y >= kHeight)
                return 2;
            capture_clicks.emplace_back(x, y);
        } else if (a == "--screenshot" && i + 1 < argc) {
            screenshot = argv[++i];
        } else if (a == "--boxes") {
            show_boxes = true;
        } else if (a == "--labels") {
            show_labels = true;
        } else if (a == "--fly") {
            fly = true;
        } else if (a == "--no-music") {
            music_wanted = false;
        } else if (a == "--no-movies") {
            movies_wanted = false;
        } else if (a == "--pos" && i + 1 < argc) {
            float xyz[3] = {0, 0, 0};
            if (game::parse_floats(argv[++i], xyz, 3) != 3) {
                print_usage(argv[0]);
                return 2;
            }
            camera.position = {xyz[0], xyz[1], xyz[2]};
            have_pos = true;
        } else if (a == "--look" && i + 1 < argc) {
            float yp[2] = {0, 0};
            if (game::parse_floats(argv[++i], yp, 2) != 2) {
                print_usage(argv[0]);
                return 2;
            }
            camera.yaw = render::radians(yp[0]);
            camera.pitch = render::radians(yp[1]);
        } else if (a.rfind("--", 0) == 0) {
            print_usage(argv[0]);
            return 2;
        } else if (map_name.empty()) {
            map_name = a;
        } else {
            print_usage(argv[0]);
            return 2;
        }
    }

    if (!capture_clicks.empty() &&
        (screenshot.empty() || smoke_mode != 0 || bench_frames > 0 ||
         capture_clicks.size() > static_cast<std::size_t>(game::kSettleFrames - 2))) {
        std::cerr << "Use --click only with --screenshot, once per available frame.\n";
        return 2;
    }
    const std::optional<std::filesystem::path> settings_directory = platform::user_data_dir();
    platform::InstallCandidates install_candidates;
    install_candidates.command_line = command_line_install;
    if (settings_directory) {
        install_candidates.persisted_setting =
            platform::load_game_install_setting(*settings_directory);
    }
    install_candidates.environment = platform::install_from_env();
    platform::InstallResolution install_resolution =
        platform::resolve_game_install(install_candidates);

    if (!install_resolution.valid()) {
        const bool command_line_workflow =
            list_only || !screenshot.empty() || bench_frames > 0 || smoke_mode != 0;
        if (command_line_workflow) {
            std::cerr << "error: "
                      << platform::install_problem_message(install_resolution.validation) << "\n";
            std::cerr << "Pass --game-dir DIR or set " << platform::kInstallEnvVar << ".\n";
            return 2;
        }
        const auto selected = game::prompt_for_game_install(install_resolution.validation);
        if (!selected) {
            return 2;
        }
        install_resolution = {platform::InstallSource::FolderSelection,
                              {platform::InstallProblem::None, *selected, {}}};
        if (settings_directory &&
            !platform::persist_game_install_setting(*settings_directory, *selected)) {
            std::cerr << "warning: could not save the selected installation path\n";
        }
    }

    const std::filesystem::path install_root = install_resolution.validation.install.root;
    const std::filesystem::path data_dir = install_resolution.validation.install.data_directory;
    const std::filesystem::path games_lod = data_dir / "Games.lod";
    std::cout << "MM6 installation: " << platform::install_source_name(install_resolution.source)
              << "\n";
    if (list_only) {
        return list_maps(data_dir);
    }
    // The acceptance journey is deterministic: whether the opening reels
    // play is the media controller's own tests to prove, not the smoke's.
    if (smoke_mode != 0) {
        movies_wanted = false;
    }
    const bool interactive_startup = screenshot.empty() && bench_frames == 0 && walk_on_start < 0 &&
                                     start_shop == 0 && open_sheet == 0 && open_pack == 0;
    const bool starts_in_world = !start_title && !force_create && !interactive_startup;
    // With no map named, the game opens where the game opens. `0x453ea0`
    // names `"oute3.odm"` and places the party in the same breath, so a bare
    // launch is a new game in New Sorpigal rather than a usage message.
    bool new_game_start = false;
    if (map_name.empty()) {
        map_name = std::string(game::kNewGameMap);
        new_game_start = true;
    }

    // The install's own MM6.ini, honored where its keys map: AlwaysRun
    // swaps the shift key's meaning, LoudMusic picks the music gain.
    // FlipOnExit has nothing here to flip and is left alone, noted.
    bool ini_always_run = false;
    bool ini_loud_music = true;
    {
        std::ifstream ini(data_dir.parent_path() / "MM6.ini");
        std::string ini_line;
        while (std::getline(ini, ini_line)) {
            if (ini_line.rfind("AlwaysRun=", 0) == 0) {
                ini_always_run = ini_line.back() == '1';
            } else if (ini_line.rfind("LoudMusic=", 0) == 0) {
                ini_loud_music = ini_line.back() == '1';
            }
        }
    }

    assets::AssetCache cache;
    cache.open(data_dir);

    // Keep the same presentation surface from the first logo through gameplay.
    // The benchmark still runs without a window or an SDL video driver.
    GameDisplay display;
    if (bench_frames == 0 && !display.open(window_scale)) {
        std::cerr << "Could not open game window: " << SDL_GetError() << '\n';
        return 1;
    }
    SDL_Window* window = display.window;
    SDL_Renderer* sdl_renderer = display.renderer;
    if (interactive_startup && !start_title && !force_create && movies_wanted &&
        !game::play_opening_media(cache, sdl_renderer)) {
        return 0;
    }

    const auto load_started = std::chrono::steady_clock::now();
    auto& session = live.session;
    if (const world::MapSessionError e =
            world::load_map_session(games_lod, data_dir, map_name, cache, session);
        e != world::MapSessionError::None) {
        std::cerr << "error: could not load " << map_name << " (code " << static_cast<int>(e)
                  << ")\n";
        return 1;
    }

    const double load_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - load_started)
            .count();

    std::cout << session.file_name << " \"" << session.title()
              << "\": " << (session.outdoor() ? "outdoor" : "indoor") << ", "
              << session.collision.size() << " collision polygons, " << session.decorations.size()
              << " decorations, " << session.actors.size() << " monsters ("
              << std::count_if(session.actors.begin(), session.actors.end(),
                               [](const auto& a) { return !a.name.empty(); })
              << " named), " << session.objects.size() << " objects ("
              << std::count_if(session.objects.begin(), session.objects.end(),
                               [](const auto& o) { return !o.name.empty(); })
              << " named)";
    if (!session.buildings.empty()) {
        std::cout << ", " << session.buildings.size() << " establishments";
    }
    if (!session.monster_spawns.empty()) {
        std::cout << ", " << session.monster_spawns.size() << " spawn points";
    }
    std::cout << "\n";

    auto& face_changes = live.face_changes;
    auto& picture_changes = live.picture_changes;
    auto& decoration_changes = live.decoration_changes;
    game::restore_script_decorations(session, decoration_changes);
    std::vector<game::AmbientSource> ambient_sources;
    const auto refresh_decoration_sounds = [&] {
        ambient_sources.clear();
        for (const auto& d : session.decorations) {
            if (d.active() && d.sound_id != 0) {
                ambient_sources.push_back({d.position, d.sound_id});
            }
        }
    };
    refresh_decoration_sounds();
    const auto apply_decorations = [&](const game::WalkOutcome& outcome) {
        if (game::apply_script_decorations(session, outcome.decorations, decoration_changes) > 0) {
            refresh_decoration_sounds();
        }
    };

    if (!have_pos) {
        if (new_game_start) {
            // The traced start: the game's x and y are this engine's x and z,
            // and its z is the height. The facing is 512 of 2048 to the turn.
            camera.position = {game::kNewGameX, game::kNewGameHeight + game::kEyeHeight,
                               game::kNewGameZ};
            camera.yaw = game::yaw_from_facing(game::kNewGameFacing);
            camera.pitch = 0.0f;
        } else if (session.outdoor()) {
            live.arrive_at_start();
            camera.yaw = 0.6f;
            camera.pitch = -0.3f;
        } else {
            camera.position = session.spawn;
            camera.position.y += game::kEyeHeight;
        }
    }

    // The tables the inspect panel reads. Both are already decoded; this is
    // the first thing that shows them.
    data::MonsterStatsTable monster_stats;
    {
        data::TextTable table;
        if (data::load_text_table(data_dir, "MONSTERS.TXT", table) == data::GameDataError::None) {
            (void)data::MonsterStatsTable::parse(table, monster_stats);
        }
    }

    // Benchmark mode: render frames into the framebuffer and report where the
    // time goes. It opens no window — what is being measured is the software
    // rasterizer, not the compositor — which also makes it usable anywhere.
    if (bench_frames > 0) {
        render::SceneRenderer bench_scene(kWidth, kHeight);
        const render::Vec3 bench_light = render::normalize(
            session.outdoor() ? render::Vec3{0.4f, 1.0f, 0.3f} : render::Vec3{0.3f, 1.0f, 0.2f});
        const render::Color bench_sky =
            session.outdoor() ? render::Color{135, 180, 220, 255} : render::Color{16, 16, 24, 255};

        // The monsters stand still through a benchmark, but they are drawn
        // from whichever side they face, as they are in the game.
        game::Mob bench_mob;
        bench_mob.reset(session, monster_stats,
                        static_cast<std::uint32_t>(session.actors.size()) + 1u);
        const std::vector<std::string> bench_shown(session.actors.size());

        // The same face bounds the game bakes, so the bench measures the
        // culled path it actually runs.
        struct BenchBound {
            render::Vec3 center{};
            float radius = 0.0f;
        };
        std::vector<BenchBound> bench_bounds(session.blv.faces.size());
        for (std::size_t i = 0; i < session.blv.faces.size(); ++i) {
            const auto& face = session.blv.faces[i];
            if (face.vertex_ids.empty()) {
                continue;
            }
            float cx = 0, cy = 0, cz = 0;
            for (const std::uint16_t v : face.vertex_ids) {
                const auto& p = session.blv.vertices[v];
                cx += p.x;
                cy += p.y;
                cz += p.z;
            }
            const auto n = static_cast<float>(face.vertex_ids.size());
            const render::Vec3 center = world::to_render_space(
                static_cast<int>(cx / n), static_cast<int>(cy / n), static_cast<int>(cz / n));
            float radius = 0.0f;
            for (const std::uint16_t v : face.vertex_ids) {
                const auto& p = session.blv.vertices[v];
                const render::Vec3 at = world::to_render_space(p.x, p.y, p.z);
                const float dx = at.x - center.x;
                const float dy = at.y - center.y;
                const float dz = at.z - center.z;
                radius = std::max(radius, std::sqrt(dx * dx + dy * dy + dz * dz));
            }
            bench_bounds[i] = {center, radius};
        }

        std::vector<double> geometry;
        std::vector<double> billboards;
        geometry.reserve(static_cast<std::size_t>(bench_frames));
        billboards.reserve(static_cast<std::size_t>(bench_frames));

        for (int i = 0; i < bench_frames; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            bench_scene.begin(camera, bench_sky, session.outdoor() ? kOutdoorLens : render::Lens{});
            if (session.outdoor()) {
                draw_outdoor(bench_scene, session, cache, bench_light);
            } else {
                draw_indoor(bench_scene, session, cache, bench_light, 1.0f, nullptr,
                            [&](std::size_t index) {
                                return index < bench_bounds.size() &&
                                       bench_bounds[index].radius > 0.0f &&
                                       !bench_scene.might_see(bench_bounds[index].center,
                                                              bench_bounds[index].radius);
                            });
            }
            const auto t1 = std::chrono::steady_clock::now();
            // Animation time advances with the frame so the billboard work is
            // not measured on one cached sprite.
            draw_billboards(bench_scene, session, cache, static_cast<std::uint32_t>(i), bench_mob,
                            camera.position, bench_shown);
            const auto t2 = std::chrono::steady_clock::now();

            using ms = std::chrono::duration<double, std::milli>;
            geometry.push_back(ms(t1 - t0).count());
            billboards.push_back(ms(t2 - t1).count());
        }

        auto report = [](const char* label, std::vector<double> v) {
            std::sort(v.begin(), v.end());
            const std::size_t p95 = (v.size() * 95) / 100;
            std::cout << "  " << label << ": median " << v[v.size() / 2] << " ms, p95 "
                      << v[p95 < v.size() ? p95 : v.size() - 1] << " ms\n";
        };
        std::vector<double> total(geometry.size());
        for (std::size_t i = 0; i < total.size(); ++i) {
            total[i] = geometry[i] + billboards[i];
        }
        std::cout << "bench " << bench_frames << " frames at " << kWidth << "x" << kHeight << "\n";
        std::cout << "  load: " << load_ms << " ms\n";
        report("geometry  ", geometry);
        report("billboards", billboards);
        report("frame     ", total);
        std::sort(total.begin(), total.end());
        std::cout << "  median fps: " << 1000.0 / total[total.size() / 2] << "\n";
        return 0;
    }

    const std::string title = "StarHaven - " + session.title() + " (" + session.file_name + ")";
    SDL_SetWindowTitle(window, title.c_str());
    SDL_Texture* screen = SDL_CreateTexture(sdl_renderer, SDL_PIXELFORMAT_ABGR8888,
                                            SDL_TEXTUREACCESS_STREAMING, kWidth, kHeight);

    if (screen == nullptr || !SDL_SetTextureScaleMode(screen, SDL_SCALEMODE_NEAREST)) {
        std::cerr << "Could not configure screen texture: " << SDL_GetError() << '\n';
        SDL_DestroyTexture(screen);
        return 1;
    }
    const bool mouse_look = screenshot.empty();
    bool cursor_free = true;
    int map_zoom = 0;
    InputRouter input;
    auto& pointer_x = input.pointer_x;
    auto& pointer_y = input.pointer_y;
    bool show_calendar = false;
    bool show_map = start_map;
    std::array<render::Color, 256> map_tile_colors{};
    bool map_colors_ready = false;

    // A one-frame capture ends before a note sounds, so do not open audio
    // devices for it at all.
    game::MusicPlayer music;
    music.set_loud(ini_loud_music);
    game::AmbientMixer ambient;
    const bool ambient_available = screenshot.empty() && ambient.open(install_root);
    bool map_audio_ready = false;
    const auto start_map_audio = [&] {
        if (!screenshot.empty()) {
            return;
        }
        if (music_wanted && session.music_track > 0 &&
            music.start(install_root, session.music_track)) {
            std::cout << "playing track " << session.music_track << "\n";
        }
        // Opened even with no ambient decorations: doors and switches
        // play their one-shots through the same mixer.
        if (ambient_available && !ambient_sources.empty()) {
            std::cout << ambient_sources.size() << " decorations make a sound\n";
        }
        map_audio_ready = true;
    };
    const auto stop_map_audio = [&] {
        music.stop();
        ambient.stop();
        map_audio_ready = false;
    };
    if (starts_in_world) {
        start_map_audio();
    }

    // Indoors a fixed overhead lamp, since a level has no sky; outdoors the
    // sun, which moves with the clock (see src/game/daylight.hpp).
    const render::Vec3 lamp = render::normalize(render::Vec3{0.3f, 1.0f, 0.2f});
    const render::Color indoor_sky{16, 16, 24, 255};

    const image::Font font = load_font(data_dir, "Lucida.fnt");
    const auto numbers = load_font(data_dir, "SMALLNUM.FNT");
    const auto arrus = load_font(data_dir, "ARRUS.FNT");
    const auto& speech_font = arrus.glyph_count() ? arrus : font;

    data::ItemStatsTable item_stats;
    (void)data::load_item_stats(data_dir, item_stats);
    // What using a thing does: the herbs' and potions' own table.
    data::UseItemTable use_items;
    (void)data::load_use_items(data_dir, use_items);
    data::SpellStatsTable spell_stats;
    (void)data::load_spell_stats(data_dir, spell_stats);

    // The party. Its names come from the game's own list; its numbers do not
    // come from anywhere, because no shipped table holds them. See
    // src/game/party.hpp.
    data::NameTable given_names;
    (void)data::load_names(data_dir, given_names);
    data::ProfessionTextTable trade_talk;
    (void)data::load_profession_text(data_dir, trade_talk);
    data::NpcProfessionTable professions;
    (void)data::load_npc_professions(data_dir, professions);
    data::NpcNewsTable rumors;
    (void)data::load_npc_news(data_dir, rumors);
    data::DescriptionTable stat_descriptions;
    data::DescriptionTable class_descriptions;
    (void)data::load_descriptions(data_dir, "stats.txt", stat_descriptions);
    (void)data::load_descriptions(data_dir, "Class.txt", class_descriptions);
    data::JournalTable award_texts;
    (void)data::load_awards(data_dir, award_texts);
    data::JournalTable quest_texts;
    (void)data::load_quests(data_dir, quest_texts);
    data::JournalTable autonote_texts;
    (void)data::load_autonotes(data_dir, autonote_texts);
    data::DescriptionTable skill_table;
    (void)data::load_descriptions(data_dir, "SkillDes.txt", skill_table);
    auto& party = live.party;
    party = game::make_party(given_names, 1);
    // The party's sixteen buff slots, on the executable's own array.
    auto& party_buffs = live.party_buffs;
    // How long since the party last slept, in world hours, and the hour it
    // was last counted at. The original keeps this as a byte and wears the
    // party down with it; see src/game/clock.hpp.
    auto& hours_awake = live.hours_awake;
    auto& fatigue_hour = live.fatigue_hour;
    // The opening quest's own seed: bit 81's designers' note reads "Set
    // when the party starts", and its journal line is "Show Sulman's letter
    // to Andover Potbello" — so a fresh party begins holding The Letter
    // (item 505) with the bit lit. `observed` for bit 81 at 0x4862c1 and the
    // item 505 grant to seat 0 at 0x485dd7 and 0x452ae5.
    bool seed_start = true;
    // Interactive startup and explicit creation use the shared point budget.
    // Direct map captures and benchmarks can enter the world immediately.
    const bool wants_creation = force_create || interactive_startup;
    const game::StartupState initial_startup_state = start_title ? game::StartupState::Title
                                                     : force_create
                                                         ? game::StartupState::PartyCreation
                                                     : wants_creation ? game::StartupState::Title
                                                                      : game::StartupState::Playing;
    game::StartupFlow startup{initial_startup_state};
    if (!startup.world_active() && mouse_look) {
        SDL_SetWindowRelativeMouseMode(window, false);
    }
    int create_slot = 0;
    int create_stat = 0;
    bool editing_name = false;
    std::string original_name;
    std::string creation_help;
    // The creation hall shapes a draft; the world's own party is replaced
    // only when a confirmed draft's seed is published through the loading
    // boundary.
    data::InterfaceStrings interface_words;
    (void)data::load_interface_strings(data_dir, interface_words);
    OpeningStory story;
    story.load(data_dir, font);
    auto creation_draft = game::starting_draft(interface_words);
    std::string creation_message;
    auto& packs = live.packs;
    int shown_member = open_sheet >= 1 && open_sheet <= 4 ? open_sheet - 1 : -1;
    int sheet_page = 0;    // which of the sheet's four framed pages shows
    int journal_page = 0;  // 0 the quests, 1 the chronicle
    bool show_quickref = start_quickref;
    auto& menu = input.menu;
    // The arena's tournament, rebuilt engine-side: the original kept its
    // waves and purses in the executable, so every number here — the four
    // ranks' level bands, counts and prizes — is this engine's own and
    // says so. The counter awards 84..87 are the table's.
    auto& arena_rank = session.progress.arena_rank;  // -1 no challenge; 0..3 Page..Lord
    auto& arena_random = live.arena_random;
    int water_phase = -1;       // last baked step of the sea's palette ring
    std::int64_t sky_day = -1;  // the day the sky was last rolled
    std::string sky_today = "sky01";
    // The bounty board, rebuilt engine-side: the original kept its posting
    // and purse in the executable, so the month's length (28 days), the
    // pick and the level-times-hundred purse are this engine's numbers,
    // marked. Award 81 and its count are the table's.
    auto& kills_this_month = live.kills_this_month;
    auto& bounty_month_paid = live.bounty_month_paid;
    // The spell book: whose is open, which school tab shows, which spell is
    // under the finger, and what each member keeps readied for the cast key.
    int book_member = -1;
    if (start_book) {
        for (std::size_t i = 0; i < party.size(); ++i) {
            if (!party[i].known_spells.empty()) {
                book_member = static_cast<int>(i);
                break;
            }
        }
    }
    int book_school = 0;
    int book_pick = 0;
    auto& readied = live.readied;
    // The bound quick spell at character +0x157c. The cast key uses a readied
    // spell first, then this binding.
    auto& quick = live.quick;
    // Shared stand-in for the weather particles' X. Rebuilt when a map opens.
    int weather_drift = 0;
    int shown_pack = open_pack >= 1 && open_pack <= 4 ? open_pack - 1 : -1;
    std::string pick_up_message;
    std::uint64_t pick_up_shown = 0;

    // Trading. The directory picks a shop; the counter is the screen.
    data::MerchantTextTable merchant_words;
    (void)data::load_merchant_text(data_dir, merchant_words);
    data::BuildingStatsTable all_buildings;
    (void)data::load_building_stats(data_dir, all_buildings);
    // The stables and docks name their destinations by area code and display
    // name, so the routes resolve through the map table.
    data::MapStatsTable map_stats;
    (void)data::load_map_stats(data_dir, map_stats);
    std::vector<game::SaveMapInfo> save_maps;
    save_maps.reserve(map_stats.size());
    for (const auto& map : map_stats.entries()) {
        save_maps.push_back({map.file_name, data::cp1252_to_utf8(map.name)});
    }
    auto save_directory = settings_directory.value_or(std::filesystem::path{"."});
    std::optional<std::filesystem::path> legacy_directory{"."};
    if (smoke_mode != 0) {
        // Direct invocations also use a separate profile. The two legs of just
        // smoke share a fresh temporary directory supplied by the runner.
        legacy_directory.reset();
        if (const char* profile = std::getenv("STARHAVEN_SMOKE_PROFILE"); profile && *profile)
            save_directory = profile;
        save_directory /= "acceptance";
        std::error_code error;
        std::filesystem::create_directories(save_directory, error);
        if (error) {
            std::cerr << "Cannot create acceptance profile\n";
            return 1;
        }
    }
    const game::SaveRepository saves{save_directory, std::move(save_maps), legacy_directory};
    auto save_slots = saves.inspect_all();
    auto& slots_view = input.slots;
    data::RandomItemTable random_items;
    data::StandardBonusTable standard_bonuses;
    data::SpecialBonusTable special_bonuses;
    (void)data::load_random_items(data_dir, random_items);
    (void)data::load_standard_bonuses(data_dir, standard_bonuses);
    (void)data::load_special_bonuses(data_dir, special_bonuses);
    auto shops_here = all_buildings.for_session(session.file_name);

    auto& gold = live.gold;
    // Food rations, the counter quest events give to and take from and a
    // camp eats.
    auto& party_food = live.party_food;
    auto& bank_gold = live.bank_gold;  // what the vault keeps; no table pays interest
    int open_shop = -1;                // an index into shops_here, or none
    int shop_pick = 0;                 // which shelf cell the gold border holds
    std::vector<game::StockItem> shop_stock;
    std::string shop_said;
    auto& opened_chests = live.opened_chests;  // a chest gives up its contents once

    // when poison last gnawed

    // A die for what is neither combat's nor a map's: potion explosions.
    auto& misc_random = live.misc_random;

    // The event walker's memory: quest bits and event variables, which are
    // the party's rather than any map's, so they survive travelling.
    auto& script_state = live.script_state;
    auto& script_item_state = live.script_item_state;
    game::ScriptItemGenerator script_item_generator{random_items, item_stats, standard_bonuses,
                                                    special_bonuses, script_item_state};
    if (seed_start) {
        script_state.bits.insert(81);
        (void)packs[0].add(505, 2, 2);  // The Letter, at its scroll art's size
    }

    // The shared quest script: 66 of the 88 face event ids that no map's own
    // script defines are GLOBAL.EVT events, and 170 of the 298 NPC topic ids
    // are too — topic id, `npctext.txt` row and global event share one id
    // space. A face falls back to it, and asking a quest giver about a topic
    // runs its event. See docs/formats/map-events.md.
    world::MapScript global_script;
    {
        lod::LodArchive icons_archive;
        std::span<const std::byte> raw;
        if (lod::LodArchive::open(data_dir / "icons.lod", icons_archive) == lod::LodError::None &&
            icons_archive.payload("GLOBAL.EVT", raw) == lod::LodArchive::PayloadError::None) {
            (void)world::MapScript::parse(raw, global_script);
        }
    }

    // Talking. The tables are all decoded; this is the first thing that uses
    // them together. See src/game/conversation.hpp.
    data::NpcDialogueTable dialogue;
    data::NpcPersonalityTable personalities;
    (void)data::load_npc_dialogue(data_dir, dialogue);
    (void)data::load_npc_personalities(data_dir, personalities);
    int talking_to = -1;  // an index into the open shop's people, or none
    // The help the party pays for: at most two, the follower panel's own
    // seat count. Wages fall due weekly, the cost column's own unit.
    auto& hirelings = live.hirelings;
    auto& promoted_awards = live.promoted_awards;  // promotion awards already stepped up
    // Spell-borne travel: when flight wears off, where Town Portal may
    // reach (outdoor towns seen, first-visit order), and the Gate Master's
    // once-a-day.
    auto& fly_until = live.fly_until;
    auto& torch_until = live.torch_until;  // Torch Light's written hours
    auto& eye_until = live.eye_until;
    eye_until = start_eye ? 1 << 30 : 0;  // Wizard Eye's written hours
    auto& eye_rank = live.eye_rank;
    eye_rank = start_eye ? 2 : 0;  // 0 monsters, 1 + treasure, 2 + interest
    // Lloyd's Beacon: the markers, capped by the caster's rank cell — "1
    // Beacon", "3 Beacons", "5 Beacons" — each decaying on its cell's own
    // clock.
    using Beacon = game::GameSession::Beacon;
    auto& beacons = live.beacons;
    bool beaconing = false;  // the marker list is open
    int beacon_capacity = 1;
    std::int64_t beacon_decay = 0;  // minutes a fresh marker lives
    auto& visited_towns = live.visited_towns;
    auto& portal_used_day = live.portal_used_day;
    bool porting = false;  // the destination list is open
    auto& next_wage_day = live.next_wage_day;
    std::string talk_answer;
    std::set<int> approaches_used;             // per conversation: 0 beg, 1 bribe, 2 threat
    int pack_cursor_x = 0, pack_cursor_y = 0;  // the pack screen's chosen cell
    bool show_journal = start_journal;
    std::array<int, 4> known_hp{};               // last seen, to spot fresh wounds
    std::array<std::uint64_t, 4> wince_until{};  // SDL ticks, per member
    // How the world sees the party: reputation moved by deeds, fame worn
    // from experience. The derivation and the deed prices are the engine's
    // own and say so where they act.
    auto& reputation = live.reputation;
    // The two counters beside it, both handed out as awards by the original.
    auto& party_deaths = live.party_deaths;
    auto& prison_terms = live.prison_terms;
    auto& greeted_npcs = live.greeted_npcs;  // who has met the party, this session
    // A passerby stopped in the street: the actor index, and the persona
    // assembled for them — a name from npcnames.txt by the sprite's own
    // gender letter, the Peasant personality's words. The assembly is the
    // engine's; every word is a table's.
    int street_talk = -1;
    std::string street_name;
    bool street_female = false;
    // A town, for Town Portal's purposes, is an outdoor map with counters —
    // the engine's own reading of the spell's "last town visited"; the
    // spell's words pick the destination, only the list is ours.
    const auto note_town = [&] {
        if (!session.outdoor() || shops_here.empty()) {
            return;
        }
        if (std::find(visited_towns.begin(), visited_towns.end(), session.file_name) ==
            visited_towns.end()) {
            visited_towns.push_back(session.file_name);
        }
    };
    note_town();
    const auto standing_for = [&](int npc_id) {
        game::Standing standing;
        standing.reputation = reputation;
        // "Reputation is decreased by one full category" while such help is
        // kept; a category is one greeting band, sized by the engine at 25.
        for (const auto& h : hirelings) {
            if (h.benefit.reputation_drop) {
                standing.reputation -= 25;
            }
        }
        long long total = 0;
        for (const auto& member : party) {
            total += member.experience;
        }
        // Fame as the average thousand of experience: the engine's own
        // derivation, the table naming no other source.
        standing.fame = static_cast<int>(total / 4 / 1000);
        standing.met_before = greeted_npcs.contains(npc_id);
        return standing;
    };

    const auto people_of = [&](const data::BuildingStatsEntry& room) {
        return live.occupants(room.id);
    };
    // A door in the world: the entrance establishments — Dungeon Ent,
    // Castle Ent and their kin — join their maps by name: 34 of the 39
    // entrance rows match a MapStats display name exactly; the five
    // regional lords' castles match none and are video-only thrones in
    // the original, left as they are. `observed`
    const auto entrance_map_of = [&](const data::BuildingStatsEntry& shop) -> std::string {
        if (shop.type.find("Ent") == std::string::npos) {
            return {};
        }
        const std::string want = data::cp1252_to_utf8(shop.name);
        for (const auto& m : map_stats.entries()) {
            if (data::cp1252_to_utf8(m.name) == want) {
                return m.file_name;
            }
        }
        return {};
    };

    // The King's Library wears its three faces by the story: the statue
    // until award 35, the freed loop until Archibald hands over the
    // Ritual (bit 177), and the empty room after. The three pictures are
    // the rows' own; the gating between them is the engine's. `inferred`
    const auto face_of = [&](const data::BuildingStatsEntry& shop) {
        if (shop.id == 168 || shop.id == 553 || shop.id == 554) {
            return !script_state.awards.contains(35)  ? 116
                   : !script_state.bits.contains(177) ? 117
                                                      : 118;
        }
        return shop.picture;
    };
    // What a counter stocks: a magic guild's shelves are its own row's
    // spell range as books; everything else is generated from its stock
    // spec.
    const auto stock_for = [&](const data::BuildingStatsEntry& shop, std::uint32_t seed) {
        if (!game::sells_goods(shop))
            return std::vector<game::StockItem>{};
        auto stock = game::guild_stock_of(shop, spell_stats, item_stats);
        if (!stock.empty()) {
            return stock;
        }
        return game::stock_of(shop, random_items, item_stats, standard_bonuses, special_bonuses,
                              seed);
    };
    if (start_shop >= 1 && start_shop <= static_cast<int>(shops_here.size())) {
        open_shop = start_shop - 1;
        const auto& shop = *shops_here[static_cast<std::size_t>(open_shop)];
        shop_stock = stock_for(shop, static_cast<std::uint32_t>(shop.id) * 2654435761U);
    }

    // The monsters start where the map put them and wander from there.
    auto& mob = live.mob;
    mob.reset(session, monster_stats, static_cast<std::uint32_t>(session.actors.size()) + 1u);
    auto& battle = live.battle;
    battle.reset(session, monster_stats, static_cast<std::uint32_t>(session.actors.size()) + 7u);
    // Turn-based: the world holds still and time passes only in rounds a
    // party action spends. The round's one second is the engine's own
    // quantum; everything inside it runs on the tables' numbers as ever.
    auto& turn_based = live.turn_based;
    int save_slot = 1;  // which of the nine files F5 and F9 speak to
    auto& pending_round = live.pending_round;
    auto& hourglass_turn = live.hourglass_turn;  // rounds resolved, for the HGLAS frames

    // Time, and when this map is next due to refill. The interval is the map's
    // own: see docs/formats/text-tables.md.
    auto& clock = live.clock;

    // The month's posted bounty: a hostile row picked by the month's own
    // number, deterministic so every hall posts the same head.
    const auto bounty_month = [&] { return static_cast<int>(clock.day() / 28); };
    const auto bounty_of = [&]() -> const data::MonsterStatsEntry* {
        std::vector<const data::MonsterStatsEntry*> pool;
        for (const auto& row : monster_stats.entries()) {
            if (row.hostility > 0 && row.level >= 3) {
                pool.push_back(&row);
            }
        }
        if (pool.empty()) {
            return nullptr;
        }
        const auto pick = static_cast<std::size_t>(bounty_month() * 2654435761U % pool.size());
        return pool[pick];
    };

    if (start_hour >= 0 && start_hour < game::kHoursPerDay) {
        clock = game::GameClock{static_cast<std::int64_t>(start_hour) * game::kMinutesPerHour};
    }
    live.initialize_timers();

    // Resolve each actor's animation group only when its pose changes.
    auto& shown_kind = live.shown_kind;
    shown_kind.assign(session.actors.size(), world::MonsterAnimation::Stand);
    std::vector<std::string> shown_animation(session.actors.size());
    std::vector<ActorPose> poses;
    auto& launches = live.launches;  // sprites a script put in the air
    auto& script_loot = live.script_loot;
    auto& script_object_effects = live.script_object_effects;

    // A spell the party fired, mid-flight: the bolt carries its blow to the
    // monster it was aimed at and lands it on arrival, the way the script
    // launches fly. The X-variant burst then lingers a moment where it hit.
    struct SpellShot {
        game::ActiveLaunch flight;
        float age = 0;
        std::size_t target = 0;
        data::SpellRange flat;
        data::SpellRange per_skill;
        int skill = 0;
        std::string element;
        std::string caster;
        std::string burst;  // the X group, empty when the table has none
        data::SpellReach reach = data::SpellReach::Single;  // what the prose reaches
    };
    std::vector<SpellShot> spell_shots;
    struct SpellBurst {
        std::string animation;
        render::Vec3 position;
        float age = 0;
    };
    std::vector<SpellBurst> spell_bursts;

    // The open screen's room, playing live: one decoder stepped at the
    // video's own pace, its frames written over the cached still so every
    // screen sees the fire move through the same lookup.
    struct RoomPlayer {
        std::string video;
        std::vector<std::byte> bytes;
        video::SmackerDecoder decoder;
        std::uint32_t frame = 0;
        std::uint64_t next_at = 0;
        bool ready = false;
    };
    RoomPlayer room;
    game::StartupMediaController movie;
    render::Texture movie_frame;
    std::string media_warning;
    std::uint64_t media_warning_until = 0;
    game::ReelClock credit_clock;

    // A single sample drives everything drawn during one frame. Captures
    // use their fixed simulation clock, independent of CPU and disk speed.
    std::uint64_t frame_ms = screenshot.empty() ? SDL_GetTicks() : 0;
    const auto finish_startup_media = [&](const game::StartupMediaReport& report) {
        std::cout << "credits: " << game::startup_media_outcome_name(report.outcome) << " ("
                  << credit_clock.frames() << " frames in " << credit_clock.elapsed(frame_ms)
                  << " ms)\n";
        ambient.stop_room();
        movie_frame = {};
        credit_clock = {};
        (void)startup.dispatch(game::startup_action_for_media_outcome(report.outcome));
        if (report.outcome == game::StartupMediaOutcome::Unavailable) {
            media_warning = report.reel + " is unavailable; continuing.";
            media_warning_until = frame_ms + 1800;
        } else if (report.outcome == game::StartupMediaOutcome::DecodeFailed) {
            media_warning = report.reel + " could not be decoded; continuing.";
            media_warning_until = frame_ms + 1800;
        }
    };

    // The campfire screen: R opens it, its buttons choose how long.
    bool rest_screen = start_rest;
    float step_timer = 0.0f;  // seconds to the next footfall

    // The opened chest's screen: which CHEST art shows and what was found.
    int chest_art = -1;
    std::string chest_note;

    // Bake static light at vertices and face centers once per load.
    IndoorLighting indoor_light;
    // Each face's centre and a radius that encloses it, baked once so the
    // frame loop can skip whole faces the camera cannot see.
    struct FaceBound {
        render::Vec3 center{};
        float radius = 0.0f;
    };
    std::vector<FaceBound> face_bounds;
    // One bounding sphere per room/sector, in render space like face_bounds.
    // Empty when the map has no sector section; in that case sector culling is
    // skipped and the per-face sphere test stands on its own.
    std::vector<FaceBound> sector_bounds;
    const auto bake_lights = [&] {
        indoor_light = {};
        face_bounds.assign(session.blv.faces.size(), {});
        if (!session.indoor()) {
            return;
        }
        indoor_light.bake(session.blv);
        for (std::size_t i = 0; i < session.blv.faces.size(); ++i) {
            const auto& face = session.blv.faces[i];
            if (face.vertex_ids.empty()) {
                continue;
            }
            float cx = 0, cy = 0, cz = 0;
            for (const std::uint16_t v : face.vertex_ids) {
                if (v >= session.blv.vertices.size()) {
                    continue;
                }
                cx += session.blv.vertices[v].x;
                cy += session.blv.vertices[v].y;
                cz += session.blv.vertices[v].z;
            }
            const auto n = static_cast<float>(face.vertex_ids.size());
            cx /= n;
            cy /= n;
            cz /= n;
            // The bound, in renderer axes like everything drawn.
            const render::Vec3 center = world::to_render_space(
                static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(cz));
            float radius = 0.0f;
            for (const std::uint16_t v : face.vertex_ids) {
                if (v >= session.blv.vertices.size()) {
                    continue;
                }
                const auto& p = session.blv.vertices[v];
                const render::Vec3 at = world::to_render_space(p.x, p.y, p.z);
                const float dx = at.x - center.x;
                const float dy = at.y - center.y;
                const float dz = at.z - center.z;
                radius = std::max(radius, std::sqrt(dx * dx + dy * dy + dz * dz));
            }
            face_bounds[i] = {center, radius};
            indoor_light.centers[i] = irradiance(indoor_light.lights, center);
        }
        indoor_light.smooth(session.blv);
    };
    // Bake a per-sector bounding sphere in render space, for coarse room
    // culling. A sector whose sphere leaves the view rejects all its faces at
    // once, before the per-face test runs. Re-run whenever the map changes.
    const auto bake_sector_bounds = [&] {
        sector_bounds.assign(session.blv.sectors.size(), {});
        for (std::size_t i = 0; i < session.blv.sectors.size(); ++i) {
            const auto& s = session.blv.sectors[i];
            const render::Vec3 corners[8] = {
                world::to_render_space(s.min_x, s.min_y, s.min_z),
                world::to_render_space(s.min_x, s.min_y, s.max_z),
                world::to_render_space(s.min_x, s.max_y, s.min_z),
                world::to_render_space(s.min_x, s.max_y, s.max_z),
                world::to_render_space(s.max_x, s.min_y, s.min_z),
                world::to_render_space(s.max_x, s.min_y, s.max_z),
                world::to_render_space(s.max_x, s.max_y, s.min_z),
                world::to_render_space(s.max_x, s.max_y, s.max_z),
            };
            render::Vec3 lo = corners[0];
            render::Vec3 hi = corners[0];
            for (int k = 1; k < 8; ++k) {
                lo.x = std::min(lo.x, corners[k].x);
                lo.y = std::min(lo.y, corners[k].y);
                lo.z = std::min(lo.z, corners[k].z);
                hi.x = std::max(hi.x, corners[k].x);
                hi.y = std::max(hi.y, corners[k].y);
                hi.z = std::max(hi.z, corners[k].z);
            }
            const render::Vec3 center{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f,
                                      (lo.z + hi.z) * 0.5f};
            float radius = 0.0f;
            for (int k = 0; k < 8; ++k) {
                const float dx = corners[k].x - center.x;
                const float dy = corners[k].y - center.y;
                const float dz = corners[k].z - center.z;
                radius = std::max(radius, std::sqrt(dx * dx + dy * dy + dz * dz));
            }
            sector_bounds[i] = {center, radius};
        }
    };
    bake_lights();
    bake_sector_bounds();

    render::SceneRenderer scene(kWidth, kHeight, kWorldView);

    int frame = 0;
    bool running = true;

    // Stand a door's vertices where its progress says, shared by the slide,
    // a thrown lever and loading a save. The caller rebuilds collision
    // after the last door it moves.

    // Step the open interior one video frame when its time comes: the
    // frame lands in the cache under the video's name, so the service and
    // talk screens see the live room through their ordinary lookup, and
    // the frame's audio chunk feeds the mixer's room voice.
    const auto advance_room = [&](std::string_view video) {
        if (video.empty()) {
            return;
        }
        if (room.video != video) {
            room = {};
            room.video = std::string(video);
            room.ready = cache.interior_bytes(room.video, room.bytes) &&
                         video::SmackerDecoder::load(room.bytes, room.decoder) ==
                             video::SmackerError::None &&
                         room.decoder.info().frame_count > 0;
        }
        if (!room.ready || frame_ms < room.next_at) {
            return;
        }
        std::span<const std::uint8_t> rgba;
        if (room.decoder.decode_frame_rgba(room.frame, rgba) == video::SmackerError::None) {
            std::vector<std::uint8_t> pixels(rgba.begin(), rgba.end());
            render::Texture picture;
            if (render::Texture::create(static_cast<std::uint16_t>(room.decoder.info().width),
                                        static_cast<std::uint16_t>(room.decoder.info().height),
                                        std::move(pixels), picture)) {
                cache.set_interior(room.video, std::move(picture));
            }
            video::SmackerAudioFrame chunk;
            // A one-frame capture must not open an audio device at all.
            if (mouse_look &&
                room.decoder.decode_audio(room.frame, 0, chunk) == video::SmackerError::None &&
                !chunk.samples.empty()) {
                const auto track = room.decoder.audio_info(0);
                ambient.play_room_chunk(chunk.samples.data(), chunk.samples.size(),
                                        static_cast<int>(track.sample_rate), track.stereo);
            }
        }
        room.frame = (room.frame + 1) % room.decoder.info().frame_count;
        const double fps = room.decoder.info().fps > 1.0 ? room.decoder.info().fps : 10.0;
        room.next_at = frame_ms + static_cast<std::uint64_t>(1000.0 / fps);
    };

    // The voice a face speaks with: the archive's lines are named exactly
    // like the portrait frames — the sheet letter and a two-digit line,
    // then an a or b take. Which line fits which moment is the
    // executable's knowledge; the numbers picked here are the engine's
    // own, marked at each call. `inferred`
    const auto speak = [&](const game::Character& who, int line) {
        if (!mouse_look) {
            return;
        }
        const std::string name = game::portrait_entry(who.face, line);
        if (name.empty()) {
            return;
        }
        // The b take when the face has one for this line, else the a.
        const bool other = (frame_ms / 731) % 2 == 1 && ambient.has(name + 'b');
        ambient.play_once(name + (other ? 'b' : 'a'));
    };

    // The named conditions a spell can set, matched by the spell's own name
    // to the same four the potions write, for the duration its rank cell
    // states — with the reader's level standing in for the skill. `inferred`
    const auto apply_buff = [&](const data::SpellStatsEntry& spell, game::Character& who,
                                int skill) -> bool {
        // The party's own buff array first: a spell that owns one of the
        // sixteen slots fills it with the power and the hours its case
        // computes, and nothing else needs to know. See src/game/buffs.hpp.
        if (const int slot = game::buff_slot_of_spell(spell.id); slot >= 0) {
            const int rank = game::rank_of(skill);
            const std::int64_t lasts =
                clock.minutes() +
                static_cast<std::int64_t>(std::max(1, skill)) * game::kSchoolBuffMinutesPerPoint;
            // A protection's power is one, two or three a point by rank;
            // the others carry the skill itself.
            const bool shields = slot <= static_cast<int>(game::PartyBuff::ProtectionFromPoison);
            party_buffs.cast(slot, lasts, shields ? game::fire_shield(skill, rank) : skill, skill);
            return true;
        }
        if (spell.id == game::kSpellDayOfProtection) {
            // "Protects the party from everything": its case fills seven
            // slots in a row, at two, three or four times the skill plus ten.
            const int rank = game::rank_of(skill);
            const int power = game::day_of_the_gods(skill, rank);
            const std::int64_t lasts =
                clock.minutes() + static_cast<std::int64_t>(std::max(1, skill)) *
                                      game::by_school_rank(game::kDayOfTheGodsHours, rank) *
                                      game::kMinutesPerHour;
            for (const int slot : game::kDayOfProtectionSlots) {
                party_buffs.cast(slot, lasts, power, skill);
            }
            return true;
        }
        const data::SpellDuration duration = data::parse_spell_duration(spell, 0);
        if (duration.empty()) {
            return false;
        }
        std::int64_t until = clock.minutes() + duration.minutes(skill);
        const std::string name = data::cp1252_to_utf8(spell.name);
        if (spell.id == game::kSpellHaste) {
            // Haste's own case: sixty-four minutes and a minute a point,
            // three at master. The table rounds the base to an hour.
            until = clock.minutes() + game::haste_minutes(skill, game::rank_of(skill));
        }
        // The character's own slots, where the executable puts them: Haste
        // slot 2, Meditation 6 and 7, Power 10 and 11 — with the power the
        // ten-plus ladder computes rather than a bare flag.
        const int rank = game::rank_of(skill);
        // The pairs first: Meditation takes Intellect and Personality, Power
        // takes Might and Endurance, both on the ten-plus ladder.
        if (spell.id == game::kSpellMeditation || spell.id == 75) {
            const int power = game::ten_plus_ladder(skill, rank);
            for (const int slot :
                 spell.id == game::kSpellMeditation ? game::kMeditationSlots : game::kPowerSlots) {
                who.buffs.cast(static_cast<std::size_t>(slot), until, power);
            }
            return true;
        }
        if (const int slot = game::character_slot_of_spell(spell.id); slot >= 0) {
            // A slot the stat getter reads carries the ten-plus ladder's own
            // number; the rest carry the skill itself.
            const bool moves_a_stat = slot >= 4;
            who.buffs.cast(static_cast<std::size_t>(slot), until,
                           moves_a_stat ? game::ten_plus_ladder(skill, rank) : skill);
            if (spell.id != game::kSpellHaste) {
                return true;
            }
        }
        if (name == "Haste") {
            who.haste_until = until;
        } else if (name == "Bless") {
            who.bless_until = until;
        } else if (name == "Heroism") {
            who.heroism_until = until;
        } else if (name == "Stone Skin") {
            who.stone_skin_until = until;
        } else {
            return false;
        }
        return true;
    };

    // Lift what a cure spell names from whoever suffers it first. Dead,
    // Stone and Eradicated stay a temple's business, the cures' own prose
    // sending them there. Returns the message, or nothing when nobody
    // suffers what this spell lifts.
    // What a healing cast gives. Three of Body's spells have their amounts
    // read straight out of the executable's spell switch — First Aid's flat
    // 5/7/10, Cure Wounds' 2 a point plus five, Power Cure's 2 a point plus
    // ten over the whole party — and everything else still answers to the
    // table's prose. See src/game/body_magic.hpp.
    const auto heal_amount = [](const data::SpellStatsEntry& spell, const data::SpellEffect& effect,
                                int points, int rank) {
        const int traced = game::traced_heal(spell.id, points, rank);
        return traced > 0 ? traced : std::max(1, effect.heal.low);
    };
    const auto pour_heal = [&party](int spell_id, int amount, std::size_t worst) -> std::string {
        if (!game::heal_reaches_party(spell_id)) {
            party[worst].hit_points =
                std::min(party[worst].max_hit_points, party[worst].hit_points + amount);
            return party[worst].name;
        }
        for (auto& member : party) {
            if (member.hit_points > 0) {
                member.hit_points = std::min(member.max_hit_points, member.hit_points + amount);
            }
        }
        return "the whole party";
    };

    const auto cure_with = [&](const data::SpellStatsEntry& spell,
                               int school_points) -> std::string {
        const data::SpellCure cure = data::parse_spell_cure(spell);
        if (cure.empty()) {
            return {};
        }
        // "If you cast this spell in time": the window is the executable's
        // own ladder, three minutes a point at normal rank, three hours at
        // expert and three days at master. Past it the prose sends you to a
        // temple, and so does this. See src/game/body_magic.hpp.
        const std::int64_t window =
            game::cure_window_minutes(school_points, game::rank_of(school_points), spell.id);
        const std::int64_t now = clock.minutes();
        std::string cured;
        bool too_late = false;
        for (auto& member : party) {
            if (member.dead() || member.affliction == "Stone" ||
                member.affliction == "Eradicated") {
                continue;
            }
            bool lifted = false;
            if (cure.poison && member.poisoned > 0) {
                if (now - member.poisoned_minute <= window) {
                    member.poisoned = 0;
                    lifted = true;
                } else {
                    too_late = true;
                }
            }
            if (cure.disease && member.diseased > 0) {
                if (now - member.diseased_minute <= window) {
                    member.diseased = 0;
                    lifted = true;
                } else {
                    too_late = true;
                }
            }
            if (!cure.affliction.empty() &&
                member.affliction.substr(0, cure.affliction.size()) == cure.affliction) {
                if (now - member.affliction_minute <= window) {
                    member.affliction.clear();
                    lifted = true;
                } else {
                    too_late = true;
                }
            }
            if (lifted) {
                cured = member.name;
                // "Awakens all of your characters": sleep lifts from the
                // whole party; the single-target cures stop at the first.
                if (cure.affliction != "Asleep") {
                    break;
                }
            }
        }
        if (!cured.empty()) {
            return data::cp1252_to_utf8(spell.name) + " lifts " + cured + "'s burden";
        }
        if (too_late) {
            return data::cp1252_to_utf8(spell.name) + " comes too late; only a temple can help now";
        }
        return {};
    };

    // The condition a spell lays on a monster, by its Spells.txt row —
    // Charm 61, Mass Fear 62, Slow 81, Paralyze 86, each described in
    // exactly those words — and whether it reaches everything in sight.
    const auto condition_of = [](int id) -> std::optional<std::pair<game::MonsterCondition, bool>> {
        switch (id) {
        case 61:
            return std::make_pair(game::MonsterCondition::Charm, false);
        case 62:
            return std::make_pair(game::MonsterCondition::Fear, true);
        case 81:
            return std::make_pair(game::MonsterCondition::Slow, false);
        case 86:
            return std::make_pair(game::MonsterCondition::Paralyze, false);
        default:
            return std::nullopt;
        }
    };
    // "Mass Fear will not work on Undead creatures." Which creatures those
    // are is not a column of any table; reading it off the names is this
    // engine's own. `inferred`
    const auto looks_undead = [](std::string_view name) {
        const std::string low = [&] {
            std::string out;
            for (const char c : name) {
                out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return out;
        }();
        for (const std::string_view kind :
             {"skeleton", "zombie", "ghost", "lich", "mummy", "spirit", "bone"}) {
            if (low.find(kind) != std::string::npos) {
                return true;
            }
        }
        return false;
    };

    // Parsed skill and enchantment powers, memoized: the tables never
    // change after load, and the equipped sync asks every frame.
    std::map<std::pair<std::string, int>, game::SkillPower> skill_power_memo;
    const auto power_of_skill = [&](const std::string& name, int points) -> game::SkillPower {
        const auto key = std::make_pair(name, points);
        if (const auto it = skill_power_memo.find(key); it != skill_power_memo.end()) {
            return it->second;
        }
        const auto* skill = skill_table.find(name);
        const game::SkillPower power =
            skill != nullptr ? game::skill_power(skill->text, points) : game::SkillPower{};
        skill_power_memo.emplace(key, power);
        return power;
    };
    std::map<std::tuple<int, int, int>, game::EnchantPower> enchant_memo;
    const auto power_of_enchant = [&](int standard, int strength, int special) {
        const auto key = std::make_tuple(standard, strength, special);
        if (const auto it = enchant_memo.find(key); it != enchant_memo.end()) {
            return it->second;
        }
        game::EnchantPower power;
        if (standard > 0) {
            if (const auto* bonus = standard_bonuses.at(static_cast<std::size_t>(standard))) {
                power = game::standard_power(*bonus, strength);
            }
        } else if (special > 0) {
            if (const auto* bonus = special_bonuses.at(static_cast<std::size_t>(special))) {
                power = game::special_power(*bonus);
            }
        }
        enchant_memo.emplace(key, power);
        return power;
    };

    // And the school skill behind a cast: the caster's points in the school's
    // own heading, the hired masters added, their level standing in only
    // when they have no points at all.
    const auto spell_skill_of = [&](const game::Character& who,
                                    const data::SpellStatsEntry& spell) {
        int points = 0;
        if (const auto it = who.skills.find(std::string(game::school_skill(spell.school)));
            it != who.skills.end()) {
            points = game::skill_points(it->second);
        }
        int mastered = 0;
        for (const auto& h : hirelings) {
            mastered = std::max(mastered, h.benefit.spell_skill_bonus);
        }
        return points > 0 ? points + mastered : who.level;
    };
    // What the party pays over a counter: the best merchant among them,
    // hired or born, bends the asking price by skills.hpp's own curve.
    const auto haggled = [&](int asking) {
        // Compare on what each member's row actually grants, not on the
        // packed byte: an expert's two points pack to 0x42, which would beat
        // a novice's forty and a hireling's ten alike.
        const auto* skill = skill_table.find("Merchant");
        int percent = 0;
        for (const auto& member : party) {
            const auto it = member.skills.find("Merchant");
            if (it == member.skills.end()) {
                continue;
            }
            percent = std::max(
                percent, skill != nullptr ? game::skill_power(skill->text, it->second).price_percent
                                          : game::skill_points(it->second));
        }
        for (const auto& h : hirelings) {
            percent = std::max(percent, h.benefit.merchant_skill_bonus);
        }
        return game::haggled_price(asking, percent);
    };

    // Whether found loot arrives already known. Trivial things — no ID
    // difficulty in their row — do; the rest need the party's best Identify
    // to reach the item's own number, or a hired Scholar's unlimited eye.
    // Points against difficulty, one for one, is the engine's own
    // comparison. `inferred`
    const auto arrives_identified = [&](const data::ItemStatsEntry& row) {
        if (row.id_rep_st <= 0) {
            return true;
        }
        for (const auto& h : hirelings) {
            if (h.benefit.identifies) {
                return true;
            }
        }
        int best = 0;
        for (const auto& member : party) {
            if (const auto it = member.skills.find("Identify"); it != member.skills.end()) {
                best = std::max(best, game::weighted_identify(it->second));
            }
        }
        // A point of Identify Item is worth 120% of itself, by the
        // executable's own weight for skill id 21.
        return best >= row.id_rep_st;
    };

    // A pack command must never substitute an unrelated item when the
    // selected cell is empty or incompatible. Mixing also needs a partner.
    const auto selected_items = [&](const game::Pack& pack, bool mixing = false) {
        std::vector<game::PackedItem> selected;
        const auto* under = pack.at(pack_cursor_x, pack_cursor_y);
        if (under == nullptr)
            return selected;
        selected.push_back(*under);
        if (mixing && use_items.find(under->item_id) != nullptr) {
            for (const auto& item : pack.items()) {
                if (&item != under && use_items.find(item.item_id) != nullptr) {
                    selected.push_back(item);
                    break;
                }
            }
        }
        return selected;
    };

    // A walked event's other payments, shared the same way. Experience goes
    // to every member alike — `inferred` from the rewards addressing the
    // party — while a cure or a permanent point lands on the character whose
    // sheet is open, else the first: the original asks who drinks from the
    // barrel, and this shell does not yet. The typed sevens run Speed before
    // Accuracy — the prose join's own order — where the sheet's runs the
    // other way, hence the index maps.
    const auto reward_note = [&](const game::WalkOutcome& outcome, std::size_t acting_member,
                                 int food_before) -> std::string {
        static constexpr std::size_t kEventStatOrder[7] = {0, 1, 2, 3, 5, 4, 6};
        static constexpr const char* kStatNames[7] = {
            "Might", "Intellect", "Personality", "Endurance", "Speed", "Accuracy", "Luck"};
        static constexpr std::size_t kEventResistOrder[5] = {
            static_cast<std::size_t>(data::Resistance::Fire),
            static_cast<std::size_t>(data::Resistance::Electricity),
            static_cast<std::size_t>(data::Resistance::Cold),
            static_cast<std::size_t>(data::Resistance::Poison),
            static_cast<std::size_t>(data::Resistance::Magic)};
        static constexpr const char* kResistNames[5] = {"Fire", "Electricity", "Cold", "Poison",
                                                        "Magic"};
        std::string note;
        const auto add = [&note](const std::string& text) {
            note += (note.empty() ? "" : "  ") + text;
        };
        // The hurts, answered by each victim's own resistance the way the
        // fight's blows are; bare physical goes unresisted.
        for (const auto& harm : outcome.harms) {
            static constexpr std::array<const char*, 6> kElements{"Phys", "Fire", "Elec",
                                                                  "Cold", "Pois", "Magic"};
            const char* type = harm.element >= 0 && harm.element < 6
                                   ? kElements[static_cast<std::size_t>(harm.element)]
                                   : "Phys";
            int total = 0;
            const auto hit_one = [&](game::Character& member) {
                if (member.hit_points <= 0) {
                    return;
                }
                const int dealt =
                    game::after_resistance(harm.amount, game::resistance_to(member, type));
                member.hit_points = std::max(0, member.hit_points - dealt);
                total += dealt;
            };
            if (harm.target >= 0 && harm.target <= 3) {
                hit_one(party[static_cast<std::size_t>(harm.target)]);
            } else if (harm.target == 4) {
                hit_one(party[acting_member]);
            } else if (harm.target == 6) {
                hit_one(party[misc_random.next() % party.size()]);
            } else {
                for (auto& member : party) {
                    hit_one(member);
                }
            }
            if (total > 0) {
                add("-" + std::to_string(total) + (harm.element == 0 ? "" : " ") +
                    (harm.element == 0 ? "" : type) + " damage");
            }
        }
        if (outcome.gold_found > 0) {
            speak(party[0], 30);  // line 30: the finder's word
            add("+" + std::to_string(outcome.gold_found) + " gold found");
        }
        if (outcome.experience_paid > 0)
            add("+" + std::to_string(outcome.experience_paid) + " experience");
        if (party_food > food_before)
            add("+" + std::to_string(party_food - food_before) + " food");
        auto& who = party[acting_member];
        if (outcome.healed_hp > 0) {
            who.hit_points = std::min(who.max_hit_points, who.hit_points + outcome.healed_hp);
        }
        if (outcome.healed_sp > 0) {
            who.spell_points = std::min(who.max_spell_points, who.spell_points + outcome.healed_sp);
        }
        for (std::size_t i = 0; i < 7; ++i) {
            if (outcome.stat_gains[i] > 0) {
                who.attributes[kEventStatOrder[i]] += outcome.stat_gains[i];
                add("+" + std::to_string(outcome.stat_gains[i]) + " " + kStatNames[i] + " for " +
                    who.name);
            }
        }
        for (std::size_t i = 0; i < 5; ++i) {
            if (outcome.resist_gains[i] > 0) {
                who.resistances[kEventResistOrder[i]] += outcome.resist_gains[i];
                add("+" + std::to_string(outcome.resist_gains[i]) + " " + kResistNames[i] +
                    " resistance for " + who.name);
            }
        }
        // A promotion award steps the matching ladder: the award names the
        // class, the class's own prose names the per-level gains.
        for (const int award : script_state.awards) {
            if (!promoted_awards.insert(award).second) {
                continue;
            }
            std::string target;
            for (const auto& row : award_texts.entries()) {
                if (row.bit == award) {
                    target = game::promotion_of(row.text);
                    break;
                }
            }
            if (target.empty()) {
                continue;
            }
            for (auto& member : party) {
                if (game::promotes_to(class_descriptions, member.class_name, target)) {
                    game::promote(member, class_descriptions, target);
                    add(member.name + " is promoted to " + member.class_name);
                }
            }
        }
        return note;
    };

    const auto report_script_gaps = [](const game::WalkOutcome& outcome, std::string_view script,
                                       int event_id) {
        for (const auto sequence : outcome.failed_decorations) {
            std::cerr << "warning: no current decoration in " << script << " event " << event_id
                      << " step " << static_cast<int>(sequence) << '\n';
        }
        for (const auto sequence : outcome.failed_items) {
            std::cerr << "warning: item generation failed in " << script << " event " << event_id
                      << " step " << static_cast<int>(sequence) << '\n';
        }
        for (const auto& [sequence, opcode] : outcome.unsupported) {
            std::cerr << "warning: unsupported script opcode " << static_cast<int>(opcode) << " in "
                      << script << " event " << event_id << " step " << static_cast<int>(sequence)
                      << '\n';
        }
    };

    // Leave this map for another, through the same loader the command line
    // uses. What does not survive the trip is exactly what belongs to the old
    // map: its sounds, its shops, its opened chests, its fight.

    game::FixedSteps simulation_steps;
    game::MapMemories staged_memories;
    const auto open_map = [&](const std::string& name, bool remember_departure = true,
                              game::TravelCost cost = {}) -> bool {
        world::MapSession next;
        if (world::load_map_session(games_lod, data_dir, name, cache, next) !=
                world::MapSessionError::None ||
            !live.enter_map(std::move(next), monster_stats, item_stats, cache,
                            remember_departure ? nullptr : &staged_memories, cost))
            return false;
        music.stop();
        if (startup.world_active() && screenshot.empty() && music_wanted &&
            session.music_track > 0) {
            (void)music.start(install_root, session.music_track);
        }
        shops_here = all_buildings.for_session(session.file_name);
        note_town();
        water_phase = -1;
        bake_lights();
        bake_sector_bounds();
        open_shop = -1;
        talking_to = -1;
        shop_stock.clear();
        shop_said.clear();
        script_message.clear();
        queued_script.reset();
        ask_context.reset();
        ask_event = -1;
        shown_animation.assign(session.actors.size(), {});
        poses.clear();
        simulation_steps.reset();
        weather_drift = 0;
        spell_shots.clear();
        spell_bursts.clear();
        map_colors_ready = false;
        show_map = false;
        show_victory = false;
        show_directory = false;
        directory_page = 0;
        overland.clear();

        refresh_decoration_sounds();
        SDL_SetWindowTitle(
            window, ("StarHaven - " + session.title() + " (" + session.file_name + ")").c_str());
        return true;
    };

    // A world request is applied across named phases, one per frame, so the
    // loading screen can report each step and the window keeps answering
    // while the world comes up. Map loading happens before any party values
    // are replaced; if it fails, the current session and its map memories
    // remain available behind the menu the request came from.
    game::SaveState pending_load;

    game::LoadingPlan load_plan;

    // The first phase: what the maps away from the party will remember.
    auto stage_load_memory = [&]() {
        staged_memories = game::load_map_memories(pending_load.remembered);
    };

    auto open_pending_world = [&]() -> bool { return open_map(pending_load.map_file, false); };

    // The last phase: the party and everything it owns, published from the
    // validated state in one pass.
    auto apply_pending_world = [&]() {
        live.apply_party(pending_load, professions);
        note_town();
        refresh_decoration_sounds();
        porting = false;
        beaconing = false;
        street_talk = -1;
        wince_until.fill(0);
        for (std::size_t i = 0; i < party.size(); ++i)
            known_hp[i] = party[i].hit_points;
    };

    // An in-world load (the F9 key) runs the same three phases in one breath.
    const auto apply_save_state = [&](const game::SaveState& state) -> bool {
        pending_load = state;
        stage_load_memory();
        if (!open_pending_world()) {
            return false;
        }
        apply_pending_world();
        return true;
    };

    // The local acceptance run (--smoke-new / --smoke-load): the journey of
    // the plan's PS-7 checklist driven through the real input path with
    // synthetic key presses, printing only non-expressive results — state
    // names, the map name, coordinates, counts, and pass/fail.
    int smoke_frame = 0;
    int smoke_play_at = -1;
    int smoke_failures = 0;
    bool smoke_walking = false;
    bool smoke_start_taken = false;
    int smoke_creation_step = 0;
    float smoke_start_x = 0.0f;
    float smoke_start_z = 0.0f;
    bool smoke_turned_on = false;
    bool smoke_turned_off = false;
    bool smoke_shop_seen = false;
    bool smoke_event_ran = false;
    bool smoke_saved = false;
    bool smoke_overland = false;
    std::int64_t smoke_departed = 0;
    std::string smoke_trace;
    auto smoke_press = [](SDL_Keycode key) {
        SDL_Event synthetic{};
        synthetic.type = SDL_EVENT_KEY_DOWN;
        synthetic.key.key = key;
        SDL_PushEvent(&synthetic);
    };
    auto smoke_line = [&](const char* step, const char* verdict, const std::string& detail) {
        std::cout << "SMOKE " << (smoke_mode == 2 ? "LOAD" : "NEW") << ' ' << step << ' ' << verdict
                  << ' ' << detail << std::endl;
    };
    auto smoke_pass = [&](const char* step, const std::string& detail) {
        smoke_line(step, "PASS", detail);
    };
    auto smoke_fail = [&](const char* step, const std::string& detail) {
        smoke_line(step, "FAIL", detail);
        ++smoke_failures;
    };
    auto smoke_skip = [&](const char* step, const std::string& detail) {
        smoke_line(step, "SKIP", detail);
    };

    Controls controls;
    const auto panel = [&]() -> Panel {
        if (script_message.active())
            return Panel::Message;
        if (show_victory)
            return Panel::Victory;
        if (!overland.empty())
            return Panel::Travel;
        if (startup.state() == game::StartupState::PartyCreation)
            return Panel::Creation;
        if (startup.state() == game::StartupState::SaveSelection)
            return Panel::Slots;
        if (startup.world_active()) {
            switch (menu.page) {
            case MenuPage::Closed:
                break;
            case MenuPage::Main:
                return Panel::GameMenu;
            case MenuPage::Settings:
                return Panel::Options;
            case MenuPage::Save:
            case MenuPage::Load:
                return Panel::Slots;
            default:
                return Panel::Confirmation;
            }
        }
        if (!startup.world_active() || show_quickref)
            return Panel::Other;
        if (ask_event >= 0)
            return Panel::Question;
        if (chest_art >= 0)
            return Panel::Chest;
        if (shown_pack >= 0)
            return Panel::Pack;
        if (street_talk >= 0 || talking_to >= 0)
            return Panel::Talk;
        if (open_shop >= 0)
            return Panel::Counter;
        if (shown_member >= 0)
            return Panel::Sheet;
        if (show_journal)
            return Panel::Journal;
        if (book_member >= 0)
            return Panel::Book;
        if (show_directory)
            return Panel::Directory;
        if (show_calendar)
            return Panel::Calendar;
        if (show_map)
            return Panel::Map;
        if (rest_screen)
            return Panel::Rest;
        if (porting)
            return Panel::Portal;
        if (beaconing)
            return Panel::Beacon;
        return Panel::World;
    };
    const auto open_slots = [&] {
        save_slots = saves.inspect_all();
        slots_view.open(save_slot);
    };
    const auto load_selected = [&] {
        const int number = slots_view.selected;
        auto& info = save_slots[static_cast<std::size_t>(number - 1)];
        game::SaveState state;
        info = saves.load(number, state);
        if (!info.loadable()) {
            slots_view.message = info.message;
        } else if (startup.state() == game::StartupState::SaveSelection) {
            pending_load = std::move(state);
            load_plan.begin(game::LoadRequestKind::SavedSlot, number);
            slots_view.message.clear();
            (void)startup.dispatch(game::StartupAction::ChooseLoad);
        } else if (apply_save_state(state)) {
            save_slot = number;
            menu.page = MenuPage::Closed;
            pick_up_message = "Loaded slot " + std::to_string(number);
            pick_up_shown = frame_ms;
        } else {
            slots_view.message = "The saved map could not be opened";
        }
    };
    const auto save_selected = [&](bool confirmed) {
        if (!confirmed) {
            auto& info = save_slots[static_cast<std::size_t>(slots_view.selected - 1)];
            info = saves.inspect(slots_view.selected);
            if (info.status != game::SaveSlotStatus::Empty) {
                menu.page = MenuPage::Overwrite;
                return;
            }
        }
        if (!saves.save(slots_view.selected, live.snapshot())) {
            menu.page = MenuPage::Save;
            slots_view.message = "Could not write the save";
            return;
        }
        save_slot = slots_view.selected;
        menu.page = MenuPage::Closed;
        pick_up_message = "Saved to slot " + std::to_string(save_slot);
        pick_up_shown = frame_ms;
    };
    bool show_worn = false;
    const auto select_page = [&](int page) {
        if (open_shop >= 0)
            return;
        const int member = std::max(shown_pack, shown_member);
        show_worn = false;
        if (page == 2) {
            shown_pack = member;
            shown_member = -1;
        } else {
            sheet_page = page;
            shown_member = member;
            shown_pack = -1;
        }
    };
    const auto raise_skill = [&](int index) {
        if (shown_member < 0)
            return;
        // Raise the numbered skill, at the staircase's price.
        auto& who = party[static_cast<std::size_t>(shown_member)];

        for (auto& [skill, points] : who.skills) {
            if (index-- != 0) {
                continue;
            }
            // The training routine's own two refusals: sixty is
            // the ceiling, and a class may never be taught what
            // its row in `0x4c2694` zeroes.
            const int cost = game::raise_cost(game::skill_points(points));
            const bool allowed =
                game::skill_points(points) < game::kSkillPointCap &&
                game::class_may_learn(game::class_id(who.class_name), game::skill_id(skill));
            pick_up_shown = frame_ms;
            if (!allowed)
                pick_up_message = "Cannot raise " + skill + " further";
            else if (who.skill_points < cost)
                pick_up_message = skill + " needs " + std::to_string(cost) + " skill points";
            else {
                pick_up_message = skill + " raised to " + std::to_string(cost);
                who.skill_points -= cost;
                // "Skill adds to Hit Points" / "...Spell
                // Points": the raise pays its whole delta at
                // once, rank doublings included, so the maxima
                // carry it through saves and promotions alike.
                const auto* row = skill_table.find(skill);
                const game::SkillPower before =
                    row != nullptr ? game::skill_power(row->text, points) : game::SkillPower{};
                ++points;
                const game::SkillPower after =
                    row != nullptr ? game::skill_power(row->text, points) : game::SkillPower{};
                who.max_hit_points += after.hp_bonus - before.hp_bonus;
                who.hit_points += after.hp_bonus - before.hp_bonus;
                if (after.sp_bonus > before.sp_bonus) {
                    who.max_spell_points += after.sp_bonus - before.sp_bonus;
                    who.spell_points += after.sp_bonus - before.sp_bonus;
                }
            }
            break;
        }
    };
    const auto remove_worn = [&](std::size_t slot) {
        if (shown_pack < 0 || slot >= game::kSlotCount)
            return;
        const auto member = static_cast<std::size_t>(shown_pack);
        auto& who = party[member];
        if (who.equipped[slot] <= 0)
            return;
        const auto* row = item_stats.at(static_cast<std::size_t>(who.equipped[slot]));
        if (row == nullptr)
            return;
        const auto& icon = cache.icon(row->picture);
        const auto off = power_of_enchant(who.worn_standard[slot], who.worn_strength[slot],
                                          who.worn_special[slot]);
        const bool ok = game::unequip(who, packs[member], static_cast<game::Slot>(slot),
                                      std::max(1, game::cells_across(icon.width())),
                                      std::max(1, game::cells_across(icon.height())), off);
        pick_up_message = ok ? "Returned to pack" : "No space in pack";
        pick_up_shown = frame_ms;
    };
    const auto present_frame = [&] {
        scene.framebuffer().quantize_rgb565();
        SDL_UpdateTexture(screen, nullptr, scene.framebuffer().color().data(), kWidth * 4);
        SDL_SetRenderDrawColor(sdl_renderer, 0, 0, 0, 255);
        SDL_RenderClear(sdl_renderer);
        SDL_RenderTexture(sdl_renderer, screen, nullptr, nullptr);
        SDL_RenderPresent(sdl_renderer);

        if (!screenshot.empty() && frame >= game::kSettleFrames) {
            if (!render::write_ppm(screenshot, scene.framebuffer())) {
                std::cerr << "error: could not write " << screenshot << "\n";
            } else {
                std::cout << "wrote " << screenshot << "\n";
            }
            running = false;
        }
    };
    const auto draw_front_end = [&] {
        // Transparent panel edges should never expose a preloaded map.
        controls.reset(panel());
        scene.framebuffer().clear({0, 0, 0, 255});
        if (startup.state() == game::StartupState::PartyCreation) {
            draw_creation(controls, scene, font, cache, creation_draft, create_slot, create_stat,
                          stat_descriptions, creation_message, editing_name);
            if (!creation_help.empty()) {
                const auto lines = game::wrap_text(font, creation_help, 484, 12);
                const int height = 20 + static_cast<int>(lines.size()) * (font.height() + 2);
                int y = (480 - height) / 2;
                fill_rect(scene.framebuffer(), 66, y, 508, height, {22, 29, 25, 255});
                draw_border(scene.framebuffer(), 66, y, 508, height, {222, 193, 113, 255});
                y += 9;
                for (const auto& line : lines) {
                    game::draw_text(scene.framebuffer(), font, 78, y, line, {245, 232, 193, 255},
                                    {0, 0, 0, 255});
                    y += font.height() + 2;
                }
            }
        }

        if (startup.media_active()) {
            // Credits own the whole frame. The opening reels have already run
            // before map construction through the same controller.
            const std::string reel{startup.movie_name()};
            if (!movie.active()) {
                std::vector<std::byte> bytes;
                (void)cache.interior_bytes(reel, bytes);
                if (const auto report = movie.begin(reel, bytes)) {
                    finish_startup_media(*report);
                }
            }
            if (movie.active() && credit_clock.due(frame_ms)) {
                game::StartupMediaFrame media_frame;
                if (const auto report = movie.advance(media_frame)) {
                    finish_startup_media(*report);
                } else if (!media_frame.rgba.empty()) {
                    std::vector<std::uint8_t> pixels(media_frame.rgba.begin(),
                                                     media_frame.rgba.end());
                    if (!render::Texture::create(static_cast<std::uint16_t>(media_frame.width),
                                                 static_cast<std::uint16_t>(media_frame.height),
                                                 std::move(pixels), movie_frame)) {
                        game::StartupMediaReport report{
                            game::StartupMediaOutcome::DecodeFailed,
                            std::string(movie.reel()),
                        };
                        movie.release();
                        finish_startup_media(report);
                    } else {
                        if (mouse_look && !media_frame.audio.empty()) {
                            ambient.play_room_chunk(media_frame.audio.data(),
                                                    media_frame.audio.size(),
                                                    static_cast<int>(media_frame.audio_rate),
                                                    media_frame.audio_channels == 2);
                        }
                        credit_clock.presented(frame_ms, media_frame.fps);
                    }
                }
            }
            if (!movie_frame.empty()) {
                // Centred on black, at its own size.
                blit(scene.framebuffer(), movie_frame, (kWidth - movie_frame.width()) / 2,
                     (kHeight - movie_frame.height()) / 2);
            }
        }
        // A reel may have just finished. Return to Title in the same frame.
        if (startup.state() == game::StartupState::SaveSelection) {
            draw_save_selection(controls, scene.framebuffer(), cache, font, save_slots, slots_view,
                                true, false);
        } else if (startup.state() == game::StartupState::Story) {
            story.draw(scene.framebuffer(), cache, frame_ms, input.story_focus, creation_message);
        } else if (startup.state() == game::StartupState::Title) {
            const int pulse = static_cast<int>((frame_ms / 90) % 12);
            draw_title(scene.framebuffer(), cache, input.title_focus, 6 - std::abs(6 - pulse));
        } else if (startup.state() == game::StartupState::LoadingWorld) {
            draw_loading(scene, font, cache, load_plan);
        }
        if (frame_ms < media_warning_until && font.glyph_count() > 0) {
            game::draw_text(scene.framebuffer(), font, 24, 390, media_warning,
                            render::Color{245, 205, 135, 255}, render::Color{0, 0, 0, 255});
        }
    };

    while (running) {
        ++frame;
        frame_ms = screenshot.empty()
                       ? SDL_GetTicks()
                       : static_cast<std::uint64_t>(frame) * 1000 / game::FixedSteps::kFrequency;
        if (load_plan.active() && startup.state() == game::StartupState::LoadingWorld) {
            // One named phase per frame: the loading screen redraws between
            // steps and the window keeps answering Quit throughout.
            switch (load_plan.phase()) {
            case 0:
                stage_load_memory();
                break;
            case 1:
                if (!open_pending_world()) {
                    if (load_plan.kind() == game::LoadRequestKind::NewGame) {
                        creation_message =
                            "The world could not be opened. Press Enter to try again.";
                    } else {
                        slots_view.message =
                            "The map could not be opened. Choose another slot or Back.";
                    }
                    (void)startup.dispatch(game::StartupAction::LoadFailed);
                }
                break;
            case 2:
                apply_pending_world();
                menu.page = MenuPage::Closed;
                if (load_plan.kind() == game::LoadRequestKind::SavedSlot)
                    save_slot = load_plan.slot();
                (void)startup.dispatch(game::StartupAction::LoadSucceeded);
                if (load_plan.kind() == game::LoadRequestKind::SavedSlot) {
                    pick_up_message = "Loaded slot " + std::to_string(load_plan.slot());
                    pick_up_shown = frame_ms;
                }
                if (!map_audio_ready) {
                    start_map_audio();
                }
                if (mouse_look && !cursor_free) {
                    SDL_SetWindowRelativeMouseMode(window, true);
                }
                break;
            }
            load_plan.advance();
        }
        if (smoke_mode != 0) {
            ++smoke_frame;
            switch (startup.state()) {
            case game::StartupState::InstallRequired:
                smoke_fail("install", "no valid game install is configured");
                running = false;
                break;
            case game::StartupState::Title:
                if (smoke_frame > 30 && smoke_frame % 30 == 0) {
                    smoke_press(smoke_mode == 1 ? SDLK_N : SDLK_L);
                }
                break;
            case game::StartupState::Story:
                smoke_press(SDLK_C);
                break;
            case game::StartupState::PartyCreation:
                // Keep the default distribution, but exercise real text input,
                // correction and a transfer of one point before confirmation.
                if (smoke_creation_step == 0) {
                    smoke_press(SDLK_P);
                    smoke_press(SDLK_MINUS);
                    smoke_press(SDLK_DOWN);
                    smoke_press(SDLK_PLUS);
                    smoke_press(SDLK_N);
                } else if (smoke_creation_step == 1) {
                    SDL_Event name{};
                    name.type = SDL_EVENT_TEXT_INPUT;
                    name.text.text = "ScoutX";
                    SDL_PushEvent(&name);
                    smoke_press(SDLK_BACKSPACE);
                    smoke_press(SDLK_RETURN);
                } else if (smoke_creation_step == 2) {
                    smoke_press(SDLK_RETURN);
                } else if (smoke_creation_step > 5) {
                    smoke_fail("creation", creation_message);
                    running = false;
                }
                ++smoke_creation_step;
                break;
            case game::StartupState::SaveSelection:
                if (smoke_frame > 60 && smoke_frame % 30 == 0) {
                    if (!slots_view.message.empty()) {
                        smoke_fail("slot", slots_view.message);
                        running = false;
                    } else {
                        smoke_press(SDLK_RETURN);  // slot 1
                    }
                }
                break;
            case game::StartupState::Playing: {
                if (!smoke_start_taken) {
                    smoke_start_taken = true;
                    smoke_play_at = smoke_frame;
                    smoke_start_x = camera.position.x;
                    smoke_start_z = camera.position.z;
                }
                const int at = smoke_frame - smoke_play_at;
                if (smoke_mode == 1 && at == 0) {
                    const bool draft_ok =
                        party[0].name == "Scout" && party[0].attributes[0] == 16 &&
                        party[0].attributes[1] == 6 &&
                        std::ranges::all_of(party, [](const auto& member) {
                            return member.skills.size() == game::kStartingSkillsRequired &&
                                   member.equipped[static_cast<std::size_t>(game::Slot::Weapon)] ==
                                       58;
                        });
                    // Observed 1.2 custom-editor grants: generated ring and
                    // Club worn/packed, gear and school books packed, spell 1
                    // per school known, and a bottle plus herb per bundle skill.
                    bool stocked = true;
                    for (std::size_t seat = 0; seat < party.size(); ++seat) {
                        std::size_t expected_pack = 1;  // generated starter ring
                        std::set<int> expected_spells;
                        for (const auto& entry : party[seat].skills) {
                            const int id = game::skill_id(entry.first);
                            if ((id >= 0 && id <= 6) || (id >= 8 && id <= 11)) {
                                ++expected_pack;
                            } else if (id >= 12 && id <= 18) {
                                ++expected_pack;
                                expected_spells.insert(1 + 11 * (id - 12));
                            } else if (id == 21 || id == 23 || id == 25 || id == 26 || id == 27 ||
                                       id == 29 || id == 30) {
                                expected_pack += 2;
                            }
                        }
                        stocked = stocked && party[seat].known_spells == expected_spells &&
                                  packs[seat].size() ==
                                      expected_pack + (seat == 0 && seed_start ? 1u : 0u);
                    }
                    const bool gate = clock.minutes() == game::kStartMinute &&
                                      camera.forward().z > 0.999f && camera.right().x > 0.999f;
                    if (draft_ok && stocked && gate)
                        smoke_pass("start", "edited party, four skills and supplies per member, "
                                            "09:00 facing north");
                    else
                        smoke_fail("start", std::string("party=") + (draft_ok ? "yes" : "no") +
                                                " supplies=" + (stocked ? "yes" : "no") +
                                                " view=" + (gate ? "yes" : "no"));
                }
                if (smoke_mode == 1 && at == 2)
                    smoke_press(SDLK_M);
                if (smoke_mode == 1 && at == 4) {
                    if (panel() != Panel::Map)
                        smoke_fail("map", "M did not open the map");
                    smoke_press(SDLK_M);
                }
                if (smoke_mode == 1 && at == 6)
                    smoke_press(SDLK_N);
                if (smoke_mode == 1 && at == 8) {
                    if (panel() != Panel::Journal || journal_page != 1)
                        smoke_fail("notes", "N did not open notes");
                    smoke_press(SDLK_N);
                }
                if (smoke_mode == 1 && at == 10)
                    smoke_press(SDLK_S);
                if (smoke_mode == 1 && at == 12) {
                    if (panel() == Panel::World && pick_up_message == "No readied spell available")
                        smoke_pass("controls", "map, notes and unassigned quick spell");
                    else
                        smoke_fail("controls", "unexpected panel or spell");
                }
                smoke_walking = smoke_mode == 1 && at >= 30 && at < 150;
                smoke_shop_seen = smoke_shop_seen || open_shop >= 0;
                if (smoke_mode == 1 && at == 150) {
                    const float moved = std::hypot(camera.position.x - smoke_start_x,
                                                   camera.position.z - smoke_start_z);
                    std::ostringstream detail;
                    detail << "moved " << static_cast<int>(moved) << " units, now x "
                           << camera.position.x << " z " << camera.position.z;
                    if (moved > 100.0f && camera.position.y > 32.0f &&
                        camera.position.z > smoke_start_z + 100.0f &&
                        std::abs(camera.position.x - smoke_start_x) < 4.0f) {
                        smoke_pass("walk", detail.str());
                    } else {
                        smoke_fail("walk", detail.str());
                    }
                }
                if (smoke_mode == 1 && at == 154)
                    smoke_press(SDLK_TAB);
                if (smoke_mode == 1 && at == 157)
                    smoke_press(SDLK_RETURN);
                if (smoke_mode == 1 && at == 160) {
                    if (panel() == Panel::Directory && !turn_based)
                        smoke_pass("directory", "Enter stayed in the directory");
                    else
                        smoke_fail("directory", "unexpected panel or combat mode");
                    if (panel() == Panel::Directory)
                        smoke_press(SDLK_TAB);
                }
                if (smoke_mode == 1 && at == 161)
                    smoke_press(SDLK_ESCAPE);
                if (smoke_mode == 1 && at == 162 && panel() == Panel::GameMenu)
                    smoke_press(SDLK_L);
                if (smoke_mode == 1 && at == 163 && panel() == Panel::Slots)
                    smoke_press(SDLK_9);
                if (smoke_mode == 1 && at == 164) {
                    if (panel() == Panel::Slots && slots_view.selected == 9 && save_slot == 1) {
                        smoke_pass("game menu", "browsing slot 9 preserved quick slot 1");
                        smoke_press(SDLK_ESCAPE);
                    } else {
                        smoke_fail("game menu", "could not browse from Escape");
                    }
                }
                if (smoke_mode == 1 && at == 165 && panel() == Panel::GameMenu)
                    smoke_press(SDLK_ESCAPE);
                if (smoke_mode == 1 && at == 166 && panel() != Panel::World)
                    smoke_fail("resume", "Escape did not return to the world");
                if (smoke_mode == 1 && at == 170) {
                    smoke_press(SDLK_RETURN);  // the fight in turns
                }
                if (smoke_mode == 1 && at >= 178 && at <= 190) {
                    smoke_trace += turn_based ? '1' : '0';
                }
                if (smoke_mode == 1 && at == 176) {
                    smoke_turned_on = turn_based;
                    smoke_press(SDLK_PERIOD);
                }
                if (smoke_mode == 1 && at == 180) {
                    if (turn_based && hourglass_turn == 1 && !pending_round)
                        smoke_pass("wait", "advanced one round");
                    else
                        smoke_fail("wait", "expected exactly one round");
                }
                if (smoke_mode == 1 && at == 182) {
                    smoke_press(SDLK_RETURN);  // and time flows again
                }
                if (smoke_mode == 1 && at == 188) {
                    // Left means the toggle is off again.
                    smoke_turned_off = !turn_based;
                    std::ostringstream detail;
                    detail << session.actors.size() << " actors on the map, entered "
                           << (smoke_turned_on ? "yes" : "no") << ", left "
                           << (smoke_turned_off ? "yes" : "no") << ", trace " << smoke_trace
                           << ", line \"" << pick_up_message << "\", ask " << ask_event
                           << ", porting " << porting << ", shop " << open_shop;
                    if (smoke_turned_on && smoke_turned_off) {
                        smoke_pass("turns", detail.str());
                    } else {
                        smoke_fail("turns", detail.str());
                    }
                }
                if (smoke_mode == 1 && at == 200) {
                    if (smoke_event < 0) {
                        smoke_skip("event", "pass --smoke-event N to exercise one map event");
                    } else if (smoke_event_ran) {
                        smoke_pass("event", "the map event ran");
                    } else {
                        smoke_fail("event", "the map event did not run");
                    }
                }
                if (smoke_mode == 1 && at == 210) {
                    if (smoke_shop_seen) {
                        smoke_pass("establishment", "the walk crossed one");
                        if (open_shop >= 0)
                            smoke_press(SDLK_B);
                    } else {
                        smoke_skip("establishment", "none entered on the scripted walk");
                    }
                }
                if (smoke_mode == 1 && at == 220) {
                    smoke_press(SDLK_F5);  // slot 1
                }
                if (smoke_mode == 1 && at == 250) {
                    const auto slot = saves.inspect(1);
                    if (smoke_saved && slot.loadable()) {
                        smoke_pass("save", "slot 1 holds " + slot.map_name + " on day " +
                                               std::to_string(slot.day));
                    } else {
                        smoke_fail("save", smoke_saved ? slot.message : "slot was not written");
                    }
                    // Leave the saved party in place for the independent load leg.
                    // Exercise travel and both speakers on the running copy.
                    smoke_overland = data::map_code_of(session.file_name) == "E3" &&
                                     !script_message.active() && open_shop < 0;
                    if (smoke_overland) {
                        smoke_departed = clock.day();
                        smoke_press(SDLK_G);
                    }
                }
                if (smoke_mode == 1 && smoke_overland) {
                    if (at == 252) {
                        for (std::size_t i = 0; i < overland.size(); ++i)
                            if (data::map_code_of(overland[i].map_file) == "D3")
                                smoke_press(SDLK_1 + static_cast<SDL_Keycode>(i));
                    }
                    if (at == 255) {
                        if (data::map_code_of(session.file_name) == "D3" &&
                            clock.day() == smoke_departed + 5 && overland.empty()) {
                            smoke_pass("travel", "reached D3 after five days");
                            walk_on_start = 43;
                        } else {
                            smoke_fail("travel", "expected D3 after five days");
                        }
                    }
                    if (at == 258)
                        smoke_press(SDLK_T);
                    if (at == 260)
                        smoke_press(SDLK_RIGHT);
                    if (at == 262) {
                        if (open_shop >= 0 &&
                            shops_here[static_cast<std::size_t>(open_shop)]->id == 154 &&
                            talking_to == 1)
                            smoke_pass("audience", "changed speakers in the throne room");
                        else
                            smoke_fail("audience", "second throne room speaker unavailable");
                    }
                }
                if (smoke_mode == 1 && at == 264) {
                    smoke_line("result", smoke_failures == 0 ? "PASS" : "FAIL",
                               std::to_string(smoke_failures) + " failing steps");
                    running = false;
                }
                if (smoke_mode == 2 && at == 30) {
                    game::SaveState saved;
                    const auto slot = saves.load(1, saved);
                    if (!slot.loadable()) {
                        smoke_fail("slot", slot.message);
                    } else {
                        const bool same_map =
                            session.file_name.size() == saved.map_file.size() &&
                            std::equal(session.file_name.begin(), session.file_name.end(),
                                       saved.map_file.begin(), [](char a, char b) {
                                           return std::tolower(static_cast<unsigned char>(a)) ==
                                                  std::tolower(static_cast<unsigned char>(b));
                                       });
                        const bool same_place = std::fabs(camera.position.x - saved.x) < 4.0f &&
                                                std::fabs(camera.position.y - saved.y) < 4.0f &&
                                                std::fabs(camera.position.z - saved.z) < 4.0f;
                        const bool same_party = party[0].name == saved.party[0].name;
                        const bool same_bits = script_state.bits == saved.bits;
                        const bool same_pack = packs[0].items().size() == saved.packs[0].size();
                        const bool same_memory =
                            opened_chests ==
                            std::set<int>(saved.opened_chests.begin(), saved.opened_chests.end());
                        if (same_map && same_place && same_party && same_bits && same_pack &&
                            same_memory) {
                            smoke_pass("confirm", saved.map_file + ", party, quest bit, pack and "
                                                                   "memory agree with slot 1");
                        } else {
                            smoke_fail("confirm", std::string("map=") + (same_map ? "y" : "n") +
                                                      " place=" + (same_place ? "y" : "n") +
                                                      " party=" + (same_party ? "y" : "n") +
                                                      " bits=" + (same_bits ? "y" : "n") +
                                                      " pack=" + (same_pack ? "y" : "n") +
                                                      " memory=" + (same_memory ? "y" : "n"));
                        }
                    }
                    smoke_line("result", smoke_failures == 0 ? "PASS" : "FAIL",
                               std::to_string(smoke_failures) + " failing steps");
                    running = false;
                }
                break;
            }
            default:
                break;
            }
            if (running && smoke_frame > 3600) {
                smoke_fail("journey", "timed out in state #" +
                                          std::to_string(static_cast<int>(startup.state())));
                running = false;
            }
        }
        if (startup.world_active() && menu.page == MenuPage::Closed) {
            music.update();
            ambient.update(camera.position, ambient_sources, session.sounds);
            // The fight's own vocabulary: each monster's attack and death play
            // the `DSOUNDS.BIN` set its DMONLIST record names at +0x08.
            // A shot from range flies the Miss column's kind at the party: the
            // sprite for each kind is this engine's pick from the frame table
            // ("ARRA" for an arrow, the spell bolts for the elements).
            for (const std::size_t shooter : battle.take_shots()) {
                if (shooter >= session.actors.size()) {
                    continue;
                }
                const int mid = session.actors[shooter].monster_id;
                const auto* row =
                    mid > 0 && static_cast<std::size_t>(mid) <= monster_stats.entries().size()
                        ? &monster_stats.entries()[static_cast<std::size_t>(mid) - 1]
                        : nullptr;
                if (row == nullptr) {
                    continue;
                }
                const std::string_view kind = game::missile_kind(*row);
                const std::string_view sprite = kind == "Arrow"  ? "ARRA"
                                                : kind == "Fire" ? "fire04"
                                                : kind == "Elec" ? "air04"
                                                : kind == "Cold" ? "cold04"
                                                : kind == "Pois" ? "earth04"
                                                                 : "dark08";
                game::ActiveLaunch bolt;
                bolt.animation = std::string(sprite);
                bolt.position = session.actors[shooter].position;
                bolt.position.y += 32.0f;
                bolt.target = camera.position;
                launches.push_back(std::move(bolt));
            }
            // A monster's cast flies its school's own bolt and speaks with the
            // spell's own sound — the same joins the party's casting uses.
            for (const auto& [caster, spell_id] : battle.take_casts()) {
                if (caster >= session.actors.size()) {
                    continue;
                }
                ambient.play_spell(spell_id);
                if (const auto* spell = spell_stats.at(static_cast<std::size_t>(spell_id))) {
                    game::ActiveLaunch bolt;
                    bolt.animation = game::spell_sprite_group(spell->school, spell->number);
                    bolt.position = session.actors[caster].position;
                    bolt.position.y += 32.0f;
                    bolt.target = camera.position;
                    launches.push_back(std::move(bolt));
                }
            }
            for (const auto& noise : battle.take_noises()) {
                if (noise.actor >= session.actors.size()) {
                    continue;
                }
                const int mid = session.actors[noise.actor].monster_id;
                const auto* row =
                    mid > 0 ? session.monsters.at(static_cast<std::size_t>(mid) - 1) : nullptr;
                if (row == nullptr || noise.action < 0 ||
                    noise.action >= static_cast<int>(row->sounds.size()) ||
                    row->sounds[static_cast<std::size_t>(noise.action)] == 0) {
                    continue;
                }
                // The record states each of the four ids outright; the Guards'
                // fidget skips one, so arithmetic from the base would miss it.
                if (const auto* sound = session.sounds.find(static_cast<std::uint32_t>(
                        row->sounds[static_cast<std::size_t>(noise.action)]))) {
                    ambient.play_once(sound->name);
                }
            }
        }

        bool want_strike = false;
        bool attack_only = false;
        std::optional<render::Vec3> click_ray;
        const auto pointer_ray = [&] {
            if (cursor_free && kWorldView.contains(pointer_x, pointer_y))
                return render::normalize(scene.ray(pointer_x + 0.5f, pointer_y + 0.5f));
            return camera.forward();
        };
        bool want_rest = false;
        // Replay one logical click per rendered panel. The window round trip
        // exercises the same SDL scaling and dispatch as physical input.
        if (frame >= 2 && static_cast<std::size_t>(frame - 2) < capture_clicks.size()) {
            const auto [x, y] = capture_clicks[static_cast<std::size_t>(frame - 2)];
            SDL_Event click{};
            click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            click.button.button = SDL_BUTTON_LEFT;
            click.button.windowID = SDL_GetWindowID(window);
            SDL_RenderCoordinatesToWindow(sdl_renderer, static_cast<float>(x) + 0.5f,
                                          static_cast<float>(y) + 0.5f, &click.button.x,
                                          &click.button.y);
            SDL_PushEvent(&click);
            click.type = SDL_EVENT_MOUSE_BUTTON_UP;
            SDL_PushEvent(&click);
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            // Mouse coordinates arrive in window space; the zones are laid
            // out in the logical 640x480.
            SDL_ConvertEventToRenderCoordinates(sdl_renderer, &event);
            const auto active = panel();
            const auto press = [&](SDL_Keycode key) {
                event = {};
                event.type = SDL_EVENT_KEY_DOWN;
                event.key.key = key;
            };
            if (active == Panel::Creation) {
                if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
                    event.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                    event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
                    creation_help.clear();
                if (editing_name) {
                    auto& name = creation_draft.members[static_cast<std::size_t>(create_slot)].name;
                    if (event.type == SDL_EVENT_TEXT_INPUT) {
                        for (char ch : std::string_view(event.text.text)) {
                            if (ch >= 32 && ch <= 126 && name.size() < 12 &&
                                (ch != ' ' || !name.empty()))
                                name += ch;
                        }
                        continue;
                    }
                    if (event.type == SDL_EVENT_KEY_DOWN ||
                        event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                        event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key != SDLK_ESCAPE &&
                            event.key.key != SDLK_RETURN && event.key.key != SDLK_KP_ENTER) {
                            if (event.key.key == SDLK_BACKSPACE && !name.empty())
                                name.pop_back();
                            continue;
                        }
                        if (name.empty() ||
                            (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
                            name = original_name;
                        editing_name = false;
                        SDL_StopTextInput(window);
                        creation_message.clear();
                        if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN)
                            continue;
                    }
                }
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                    event.button.button == SDL_BUTTON_RIGHT) {
                    const auto command = controls.hit(active, static_cast<int>(event.button.x),
                                                      static_cast<int>(event.button.y));
                    creation_help = "Click a name to edit it. Select a character and class. Spend "
                                    "all 50 points and choose two green skills per member. Click a "
                                    "green skill to remove it.";
                    if (command) {
                        const auto describe = [&](const data::DescriptionTable& table,
                                                  std::string_view name) {
                            if (const auto* row = table.find(name); row && !row->text.empty())
                                creation_help = std::string(name) + "   " +
                                                data::cp1252_to_utf8(row->text.front());
                        };
                        const auto value = static_cast<std::size_t>(command->value);
                        if (command->action == Action::Attribute)
                            describe(stat_descriptions,
                                     game::stat_label(stat_descriptions, value % 10));
                        if (command->action == Action::ChooseClass)
                            describe(class_descriptions, game::kBaseClasses[value]);
                        if (command->action == Action::Member)
                            describe(class_descriptions, creation_draft.members[value].class_name);
                        if (command->action == Action::ChooseSkill)
                            describe(skill_table, game::kSkillNames[value % 100]);
                    }
                    continue;
                }
            }
            const auto result = input.route(event, active, startup.state(),
                                            queued_script.has_value(), cursor_free, controls);
            switch (result) {
            case InputResult::Forward:
                break;
            case InputResult::Consumed:
                continue;
            case InputResult::Fullscreen:
                fullscreen = !fullscreen;
                SDL_SetWindowFullscreen(window, fullscreen);
                continue;
            case InputResult::Smaller:
            case InputResult::Larger:
                if (!fullscreen) {
                    int width = 0;
                    int height = 0;
                    SDL_GetWindowSize(window, &width, &height);
                    const int current = std::min(width / kWidth, height / kHeight);
                    const int next =
                        std::clamp(current + (result == InputResult::Larger ? 1 : -1), 1, 6);
                    SDL_SetWindowSize(window, kWidth * next, kHeight * next);
                }
                continue;
            case InputResult::TitleNew:
                ambient.play_once("ClickStart");
                story.started = frame_ms;
                story.skipped = false;
                creation_message.clear();
                (void)startup.dispatch(game::StartupAction::ChooseNewGame);
                continue;
            case InputResult::SkipStory:
                story.skipped = true;
                continue;
            case InputResult::QuickStart:
                if (!game::start_campaign(
                        game::starting_draft(interface_words), seed_start, item_stats,
                        game::StarterGenerationTables{random_items, standard_bonuses,
                                                      special_bonuses},
                        cache, pending_load, true, static_cast<std::uint32_t>(SDL_GetTicks()))) {
                    creation_message = "Check the installed party and item data.";
                    continue;
                }
                (void)startup.dispatch(game::StartupAction::QuickStart);
                load_plan.begin(game::LoadRequestKind::NewGame, 0);
                continue;
            case InputResult::CreateParty:
            case InputResult::NewParty:
                creation_draft = game::starting_draft(interface_words, false);
                create_stat = 0;
                creation_help.clear();
                create_slot = 0;
                creation_message.clear();
                (void)startup.dispatch(result == InputResult::CreateParty
                                           ? game::StartupAction::CreateParty
                                           : game::StartupAction::ChooseNewGame);
                continue;
            case InputResult::TitleLoad:
                ambient.play_once("ClickStart");
                (void)startup.dispatch(game::StartupAction::ChooseLoad);
                open_slots();
                continue;
            case InputResult::Credits:
                ambient.play_once("ClickStart");
                (void)startup.dispatch(game::StartupAction::ChooseCredits);
                stop_map_audio();
                continue;
            case InputResult::Quit:
                if (startup.state() == game::StartupState::Title) {
                    ambient.play_once("ClickStart");
                    (void)startup.dispatch(game::StartupAction::ChooseExit);
                } else {
                    (void)startup.dispatch(game::StartupAction::Quit);
                }
                running = false;
                continue;
            case InputResult::BackToTitle:
                (void)startup.dispatch(game::StartupAction::Back);
                continue;
            case InputResult::OpenSlots:
                open_slots();
                [[fallthrough]];
            case InputResult::MenuChoice:
                ambient.play_once("ClickIn");
                continue;
            case InputResult::SaveSlot:
            case InputResult::Overwrite:
                save_selected(result == InputResult::Overwrite);
                continue;
            case InputResult::LoadSlot:
                load_selected();
                continue;
            }
            const bool escape = event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE;
            const bool mouse = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            if ((mouse || escape) && active != Panel::Other && active != Panel::Message) {
                const bool back = escape || event.button.button == SDL_BUTTON_RIGHT;
                if (active == Panel::Rest) {
                    if (back) {
                        rest_screen = false;
                        continue;
                    }
                } else if (active == Panel::World) {
                    if (mouse && back)
                        continue;
                    if (mouse && event.button.button == SDL_BUTTON_LEFT &&
                        (!cursor_free || kWorldView.contains(pointer_x, pointer_y))) {
                        click_ray = pointer_ray();
                        if ((SDL_GetModState() & SDL_KMOD_CTRL) != 0) {
                            press(SDLK_S);
                        } else if (const auto take =
                                       game::pointed_item(session, camera.position, *click_ray)) {
                            pick_up_message = game::take_nearby(session, item_stats, cache,
                                                                camera.position, packs, take);
                            if (pick_up_message.empty())
                                pick_up_message = "No room in the packs";
                            pick_up_shown = frame_ms;
                            continue;
                        } else {
                            const auto actor = game::aimed_actor(session, battle, camera.position,
                                                                 *click_ray, game::kPartyReach);
                            const auto id =
                                actor == game::kNoActor ? 0 : session.actors[actor].monster_id;
                            if (id > 0 && std::cmp_less_equal(id, monster_stats.entries().size()) &&
                                monster_stats.entries()[static_cast<std::size_t>(id - 1)]
                                        .hostility == 0)
                                press(SDLK_T);
                            else {
                                want_strike = true;
                                attack_only = actor != game::kNoActor;
                                continue;
                            }
                        }
                    } else if (mouse && cursor_free && event.button.button == SDL_BUTTON_LEFT) {
                        if (const auto cmd = controls.hit(active, static_cast<int>(event.button.x),
                                                          static_cast<int>(event.button.y))) {
                            if (cmd->action == Action::Key)
                                press(static_cast<SDL_Keycode>(cmd->value));
                        } else {
                            const int mx = static_cast<int>(event.button.x);
                            const int my = static_cast<int>(event.button.y);
                            const int button = hud_button_at(mx, my);
                            if (button >= 0)
                                ambient.play_once("ClickIn");
                            switch (button) {
                            case 0:
                                press(SDLK_J);
                                break;
                            case 1:
                                press(SDLK_N);
                                break;
                            case 2:
                                show_map = true;
                                break;
                            case 3:
                                show_calendar = true;
                                break;
                            case 4:
                                press(SDLK_B);
                                break;
                            case 5:
                                press(SDLK_R);
                                break;
                            case 6:
                                show_quickref = true;
                                break;
                            case 7:
                                menu.open();
                                break;
                            case 8:
                                map_zoom = std::max(-2, map_zoom - 1);
                                break;
                            case 9:
                                map_zoom = std::min(2, map_zoom + 1);
                                break;
                            default:
                                if (const int chosen = portrait_at(mx, my); chosen >= 0) {
                                    ambient.play_once("ClickIn");
                                    shown_member = chosen;
                                    shown_pack = -1;
                                }
                            }
                        }
                        // A raw HUD click belongs only to the world, even if it
                        // just opened a panel that dismisses on any button.
                        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                            continue;
                    }
                } else if (active == Panel::Chest || active == Panel::Victory) {
                    press(SDLK_RETURN);
                } else if (active == Panel::Question) {
                    if (mouse) {
                        if (back)
                            press(SDLK_ESCAPE);
                        else if (event.button.y >= 54 && event.button.y < 85 &&
                                 event.button.x >= 12 && event.button.x < 140)
                            press(SDLK_RETURN);
                        else
                            continue;
                    }
                } else {
                    std::optional<Command> command;
                    if (back)
                        command = Command{Action::Close};
                    else if (event.button.button == SDL_BUTTON_LEFT && event.button.x >= 0 &&
                             event.button.y >= 0)
                        command = controls.hit(active, static_cast<int>(event.button.x),
                                               static_cast<int>(event.button.y));
                    if (!command)
                        continue;
                    const int value = command->value;
                    switch (command->action) {
                    case Action::Scale:
                    case Action::Fullscreen:
                        // Settings commands are consumed by the menu router.
                        continue;
                    case Action::Key:
                        press(static_cast<SDL_Keycode>(value));
                        break;
                    case Action::Previous:
                        press(SDLK_LEFT);
                        break;
                    case Action::Next:
                        press(SDLK_RIGHT);
                        break;
                    case Action::Confirm:
                        press(SDLK_RETURN);
                        break;
                    case Action::Member:
                        if (active == Panel::Sheet)
                            shown_member = value;
                        else if (active == Panel::Pack)
                            shown_pack = value;
                        else
                            press(SDLK_1 + static_cast<SDL_Keycode>(value));
                        if (active == Panel::Sheet || active == Panel::Pack)
                            continue;
                        break;
                    case Action::EditName:
                        create_slot = value;
                        press(SDLK_N);
                        break;
                    case Action::Attribute:
                        create_slot = value / 10;
                        create_stat = value % 10;
                        creation_message.clear();
                        continue;
                    case Action::Adjust:
                        press(value > 0 ? SDLK_PLUS : SDLK_MINUS);
                        break;
                    case Action::ChooseClass:
                        creation_draft.change_class(static_cast<std::size_t>(create_slot),
                                                    static_cast<std::size_t>(value));
                        creation_message.clear();
                        continue;
                    case Action::ChooseSkill:
                        create_slot = value / 100;
                        if (!creation_draft.toggle_skill(static_cast<std::size_t>(create_slot),
                                                         value % 100))
                            creation_message = "Only two green skills. Click one to remove.";
                        else
                            creation_message.clear();
                        continue;
                    case Action::Face:
                    case Action::PreviousFace:
                        create_slot = value;
                        if (command->action == Action::PreviousFace) {
                            auto& face =
                                creation_draft.members[static_cast<std::size_t>(value)].face;
                            face = (face + game::kFaceCount - 2) % game::kFaceCount;
                        }
                        press(SDLK_F);
                        break;
                    case Action::Remove:
                        remove_worn(static_cast<std::size_t>(value));
                        continue;
                    case Action::Page:
                        select_page(value);
                        continue;
                    case Action::Worn:
                        show_worn = !show_worn;
                        continue;
                    case Action::RaiseSkill:
                        raise_skill(value);
                        continue;
                    case Action::Cell:
                        pack_cursor_x = value % game::kPackWidth;
                        pack_cursor_y = value / game::kPackWidth;
                        continue;
                    case Action::Spell:
                        book_pick = value;
                        continue;
                    case Action::School:
                        book_school = value;
                        book_pick = 0;
                        continue;
                    case Action::Stock:
                        shop_pick = value;
                        shop_said.clear();
                        continue;
                    case Action::Speaker:
                        talking_to = value;
                        talk_answer.clear();
                        approaches_used.clear();
                        continue;
                    case Action::Directory:
                        directory_page = value;
                        continue;
                    case Action::Close:
                        switch (active) {
                        case Panel::Sheet:
                            shown_member = -1;
                            continue;
                        case Panel::Pack:
                            shown_pack = -1;
                            continue;
                        case Panel::Book:
                            book_member = -1;
                            continue;
                        case Panel::Map:
                            show_map = false;
                            continue;
                        case Panel::Calendar:
                            show_calendar = false;
                            continue;
                        case Panel::Journal:
                            show_journal = false;
                            continue;
                        case Panel::Directory:
                            show_directory = false;
                            continue;
                        case Panel::Portal:
                            porting = false;
                            continue;
                        case Panel::Beacon:
                            beaconing = false;
                            continue;
                        case Panel::Counter:
                            press(SDLK_B);
                            break;
                        case Panel::Talk:
                            press(SDLK_T);
                            break;
                        default:
                            press(SDLK_ESCAPE);
                            break;
                        }
                        break;
                    }
                }
            }
            if (event.type == SDL_EVENT_KEY_DOWN && active == Panel::World) {
                const auto key = event.key.key;
                if (key == SDLK_M) {
                    show_map = true;
                    continue;
                }
                if (key == SDLK_Z) {
                    show_quickref = true;
                    continue;
                }
                if (key == SDLK_N || (cursor_free && key == SDLK_Q) || key == SDLK_J) {
                    journal_page = key == SDLK_N ? 1 : 0;
                    show_journal = true;
                    continue;
                }
                if (key == SDLK_C)
                    event.key.key = SDLK_B;
                if (key == SDLK_A && cursor_free) {
                    if (!turn_based || !event.key.repeat) {
                        want_strike = true;
                        attack_only = true;
                    }
                    continue;
                }
                if (!cursor_free && !click_ray && key == SDLK_S)
                    continue;
                if (key == SDLK_HOME) {
                    camera.pitch = 0;
                    continue;
                }
            }
            if (event.type == SDL_EVENT_KEY_DOWN && active == Panel::Map &&
                event.key.key == SDLK_M) {
                if (!event.key.repeat)
                    show_map = false;
                continue;
            }
            if (event.type == SDL_EVENT_KEY_DOWN && active == Panel::Journal &&
                (event.key.key == SDLK_N || event.key.key == SDLK_Q)) {
                if (!event.key.repeat)
                    show_journal = false;
                continue;
            }
            if (active == Panel::Pack && open_shop < 0 && event.type == SDL_EVENT_MOUSE_WHEEL &&
                event.wheel.y != 0) {
                select_page(event.wheel.y > 0 ? 1 : 3);
                continue;
            }
            if (active == Panel::Counter && event.type == SDL_EVENT_KEY_DOWN &&
                event.key.key == SDLK_I &&
                !game::sells_goods(*shops_here[static_cast<std::size_t>(open_shop)]))
                continue;
            if (event.type == SDL_EVENT_KEY_DOWN && !accepts_panel_key(active, event.key.key))
                continue;
            // Dispatch the selected shelf item now. A queued key could be
            // consumed on a different screen if another click opens a pack.
            if (active == Panel::Counter && event.type == SDL_EVENT_KEY_DOWN &&
                (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) &&
                shop_pick >= 0 && shop_pick < 9 &&
                static_cast<std::size_t>(shop_pick) < shop_stock.size()) {
                const auto& shop = *shops_here[static_cast<std::size_t>(open_shop)];
                if (shop.type != "Town Hall" && shop.type != "City Council" &&
                    entrance_map_of(shop).empty())
                    press(SDLK_1 + static_cast<SDL_Keycode>(shop_pick));
            }
            if (event.type == SDL_EVENT_QUIT) {
                movie.release();
                ambient.stop_room();
                (void)startup.dispatch(game::StartupAction::Quit);
                running = false;
            } else if (script_message.active()) {
                // A modal owns the entire input batch, including Escape and saves.
                if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                    const auto key = event.key.key;
                    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
                        script_message.dismiss();
                    } else if (key == SDLK_UP || key == SDLK_PAGEUP) {
                        script_message.scroll = std::max(0, script_message.scroll - 1);
                    } else if (key == SDLK_DOWN || key == SDLK_PAGEDOWN) {
                        ++script_message.scroll;
                    }
                } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                           event.button.button == SDL_BUTTON_LEFT) {
                    script_message.dismiss();
                }
            } else if (show_victory) {
                if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                    (event.key.key == SDLK_RETURN || event.key.key == SDLK_ESCAPE ||
                     event.key.key == SDLK_KP_ENTER))
                    show_victory = false;
            } else if (!overland.empty()) {
                if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat)
                    continue;
                const auto key = event.key.key;
                if (key == SDLK_ESCAPE || key == SDLK_G)
                    overland.clear();
                else if (key >= SDLK_1 && key <= SDLK_9 && key - SDLK_1 < overland.size()) {
                    const auto route = overland[key - SDLK_1];
                    if (open_map(route.map_file, true, {0, route.days})) {
                        live.arrive_at_start();
                        pick_up_message = "After " + std::to_string(route.days) +
                                          " days you arrive in " + session.title();
                    } else {
                        overland.clear();
                        pick_up_message = "The road is closed";
                    }
                    pick_up_shown = frame_ms;
                }
            } else if (startup.media_active()) {
                // The input router forwards only fresh skip gestures here.
                if (const auto report = movie.skip()) {
                    finish_startup_media(*report);
                }
            } else if (active == Panel::World && event.type == SDL_EVENT_KEY_DOWN &&
                       arena_rank < 0 && session.file_name == "zarena.blv" &&
                       event.key.key >= SDLK_1 && event.key.key <= SDLK_4 && shown_member < 0 &&
                       shown_pack < 0 && open_shop < 0 && !battle.anything_alive()) {
                // The challenge taken at the gate: the rank picks a level
                // band and a crowd, both the engine's numbers.
                arena_rank = static_cast<int>(event.key.key - SDLK_1);
                const int low = 3 + arena_rank * 12;
                const int high = 15 + arena_rank * 20;
                std::vector<int> pool;
                for (const auto& row : monster_stats.entries()) {
                    if (row.level >= low && row.level <= high && row.hostility > 0) {
                        pool.push_back(row.id);
                    }
                }
                const int crowd = 3 + arena_rank * 2;
                bool any = false;
                for (int i = 0; i < crowd && !pool.empty(); ++i) {
                    const int id = pool[arena_random.next() % pool.size()];
                    const auto [dx, dy] = world::spawn_offset(i, crowd);
                    const render::Vec3 at{camera.position.x + dx * 4.0f, camera.position.y,
                                          camera.position.z + dy * 4.0f};
                    any = world::summon_actor(monster_stats, cache, id, at, session) || any;
                }
                if (any) {
                    battle.recruit(session, monster_stats);
                    mob.recruit(session, monster_stats);
                    shown_kind.resize(session.actors.size(), world::MonsterAnimation::Stand);
                    shown_animation.resize(session.actors.size());
                    pick_up_message = "The crowd roars";
                    pick_up_shown = frame_ms;
                } else {
                    arena_rank = -1;
                }
            } else if (show_quickref && (event.type == SDL_EVENT_KEY_DOWN ||
                                         event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)) {
                show_quickref = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN && chest_art >= 0) {
                chest_art = -1;
            } else if (event.type == SDL_EVENT_KEY_DOWN && book_member >= 0) {
                // The book holds the keys while it is open.
                const auto key = event.key.key;
                auto& who = party[static_cast<std::size_t>(book_member)];
                const auto schools = schools_known(who);
                if (key == SDLK_ESCAPE || key == SDLK_B) {
                    book_member = -1;
                } else if (key >= SDLK_1 && key <= SDLK_4) {
                    book_member = static_cast<int>(key - SDLK_1);
                    book_school = 0;
                    book_pick = 0;
                } else if (key == SDLK_LEFT || key == SDLK_RIGHT) {
                    const int count = static_cast<int>(schools.size());
                    if (count > 0) {
                        book_school = (book_school + (key == SDLK_LEFT ? count - 1 : 1)) % count;
                        book_pick = 0;
                    }
                } else if (key == SDLK_UP || key == SDLK_DOWN) {
                    int count = 0;
                    if (!schools.empty()) {
                        const auto school = schools[static_cast<std::size_t>(
                            std::clamp(book_school, 0, static_cast<int>(schools.size()) - 1))];
                        for (const int id : who.known_spells) {
                            const auto* spell = spell_stats.at(static_cast<std::size_t>(id));
                            count += spell != nullptr && spell->school == school ? 1 : 0;
                        }
                    }
                    if (count > 0) {
                        book_pick = (book_pick + (key == SDLK_UP ? count - 1 : 1)) % count;
                    }
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                    if (!schools.empty()) {
                        const auto school = schools[static_cast<std::size_t>(
                            std::clamp(book_school, 0, static_cast<int>(schools.size()) - 1))];
                        std::vector<int> page;
                        for (const int id : who.known_spells) {
                            const auto* spell = spell_stats.at(static_cast<std::size_t>(id));
                            if (spell != nullptr && spell->school == school) {
                                page.push_back(id);
                            }
                        }
                        if (!page.empty()) {
                            const auto at = static_cast<std::size_t>(
                                std::clamp(book_pick, 0, static_cast<int>(page.size()) - 1));
                            readied[static_cast<std::size_t>(book_member)] = page[at];
                            const auto* spell = spell_stats.at(static_cast<std::size_t>(page[at]));
                            pick_up_message =
                                who.name + " readies " + data::cp1252_to_utf8(spell->name);
                            pick_up_shown = frame_ms;
                            book_member = -1;
                        }
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
                if (ask_event >= 0) {
                    ask_event = -1;  // the question can simply be walked away from
                    ask_context.reset();
                } else if (startup.state() == game::StartupState::PartyCreation) {
                    (void)startup.dispatch(game::StartupAction::Back);
                    // Cancelling discards the draft: a fresh one is dealt from
                    // the same names, so re-entry starts clean.
                    creation_draft = game::starting_draft(interface_words);
                    create_stat = 0;
                    creation_help.clear();
                    creation_message.clear();
                    if (startup.world_active() && !map_audio_ready)
                        start_map_audio();
                    if (mouse_look) {
                        SDL_SetWindowRelativeMouseMode(window, false);
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN &&
                       startup.state() == game::StartupState::PartyCreation) {
                const auto index = static_cast<std::size_t>(create_slot);
                auto& who = creation_draft.members[index];
                const auto key = event.key.key;
                creation_message.clear();
                if (key >= SDLK_1 && key <= SDLK_4)
                    create_slot = static_cast<int>(key - SDLK_1);
                else if (key == SDLK_C)
                    creation_draft.change_class(
                        index,
                        (static_cast<std::size_t>(game::class_family_of(who.class_name)) + 1) %
                            game::kBaseClasses.size());
                else if (key == SDLK_F)
                    who.face = (who.face + 1) % game::kFaceCount;
                else if (key == SDLK_N && SDL_StartTextInput(window)) {
                    editing_name = true;
                    original_name = who.name;
                    who.name.clear();
                    creation_message = "Type a name. Enter accepts, Esc cancels.";
                } else if (key == SDLK_R || key == SDLK_P) {
                    creation_draft = game::starting_draft(interface_words, key == SDLK_P);
                    create_slot = 0;
                    create_stat = 0;
                } else if (key == SDLK_UP || key == SDLK_DOWN)
                    create_stat = (create_stat + (key == SDLK_UP ? 6 : 1)) % 7;
                else if (key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_KP_PLUS ||
                         key == SDLK_MINUS || key == SDLK_KP_MINUS) {
                    if (!creation_draft.adjust(index, static_cast<std::size_t>(create_stat),
                                               key == SDLK_MINUS || key == SDLK_KP_MINUS ? -1 : 1))
                        creation_message = "At limit or out of points.";
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                    if (creation_draft.remaining() < 0)
                        creation_message = "Reduce stats to cover the missing points.";
                    else if (creation_draft.remaining() != 0)
                        creation_message = "Spend all points before starting.";
                    else if (!creation_draft.ready())
                        creation_message = "Each member needs a name and four skills.";
                    else if (!game::start_campaign(creation_draft, seed_start, item_stats,
                                                   game::StarterGenerationTables{random_items,
                                                                                 standard_bonuses,
                                                                                 special_bonuses},
                                                   cache, pending_load, false,
                                                   static_cast<std::uint32_t>(SDL_GetTicks())))
                        creation_message = "Check the installed starting item data.";
                    else {
                        if (map_audio_ready)
                            stop_map_audio();
                        creation_help.clear();
                        (void)startup.dispatch(game::StartupAction::ConfirmParty);
                        load_plan.begin(game::LoadRequestKind::NewGame, 0);
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && ask_event >= 0) {
                // A question holds the keys: letters and digits spell the
                // answer, Enter gives it, and the event resumes at the step
                // the answer earns — its own "Wrong!" on a miss.
                const auto key = event.key.key;
                if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                    const auto lower = [](std::string_view text) {
                        std::string out;
                        for (const char c : text) {
                            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        }
                        return out;
                    };
                    const auto answer_at = [&](int index) {
                        return index >= 0 && static_cast<std::size_t>(index) <
                                                 session.script_strings.size()
                                   ? lower(
                                         session.script_strings.at(static_cast<std::size_t>(index)))
                                   : std::string();
                    };
                    const std::string given = lower(ask_typed);
                    const bool match =
                        !given.empty() && (given == answer_at(ask_pending.answer_a) ||
                                           given == answer_at(ask_pending.answer_b));
                    if (ask_context) {
                        ask_context->sequence =
                            match ? ask_pending.step_on_match : ask_pending.step_on_miss;
                        queued_script = std::move(ask_context);
                        ask_context.reset();
                    }
                    ask_event = -1;
                } else if (key == SDLK_BACKSPACE && !ask_typed.empty()) {
                    ask_typed.pop_back();
                } else if (key == SDLK_SPACE && ask_typed.size() < 40) {
                    ask_typed += ' ';
                } else if (key >= SDLK_A && key <= SDLK_Z && ask_typed.size() < 40) {
                    ask_typed += static_cast<char>('a' + (key - SDLK_A));
                } else if (key >= SDLK_0 && key <= SDLK_9 && ask_typed.size() < 40) {
                    ask_typed += static_cast<char>('0' + (key - SDLK_0));
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                       active == Panel::World && event.key.key == SDLK_F2) {
                cursor_free = !cursor_free;
                input.inspecting = false;
                pick_up_message = cursor_free ? "Pointer mode" : "Mouse look (F2 to release)";
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                       event.key.key == SDLK_G && startup.world_active() && open_shop < 0 &&
                       shown_pack < 0 && shown_member < 0 && !rest_screen) {
                overland = game::overland_routes(session.file_name, map_stats);
                if (overland.empty()) {
                    pick_up_message = "Return outdoors to travel overland";
                    pick_up_shown = frame_ms;
                } else {
                    show_directory = false;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_TAB &&
                       (active == Panel::World || active == Panel::Directory)) {
                show_directory = !show_directory;
                directory_page = 0;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_C) {
                if (shown_pack >= 0 && open_shop >= 0) {
                    shown_pack = -1;
                    continue;
                }
                if (shown_pack >= 0)
                    sheet_page = 0;
                shown_member = shown_member < 0 ? std::max(shown_pack, 0) : -1;
                shown_pack = -1;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_E &&
                       shown_pack >= 0) {
                pick_up_message = "Select a wearable item";
                pick_up_shown = frame_ms;
                auto& who = party[static_cast<std::size_t>(shown_pack)];
                auto& pack = packs[static_cast<std::size_t>(shown_pack)];
                for (const auto& carried : selected_items(pack)) {
                    const auto* row = item_stats.at(static_cast<std::size_t>(carried.item_id));
                    if (row == nullptr) {
                        continue;
                    }
                    game::Slot slot = game::slot_for(row->equip_type);
                    if (slot == game::Slot::Count) {
                        continue;
                    }
                    // A one-handed blade may take the left hand — the
                    // Shield slot — when the weapon skill's own line
                    // permits it at the wearer's rank, and the right hand
                    // is already full.
                    if (slot == game::Slot::Weapon &&
                        row->equip_type == data::ItemEquipType::Weapon &&
                        who.equipped[static_cast<std::size_t>(game::Slot::Weapon)] > 0 &&
                        who.equipped[static_cast<std::size_t>(game::Slot::Shield)] == 0 &&
                        !row->skill_group.empty()) {
                        int points = 0;
                        if (const auto it = who.skills.find(row->skill_group);
                            it != who.skills.end()) {
                            points = game::skill_points(it->second);
                        }
                        if (const auto* skill = skill_table.find(row->skill_group);
                            skill != nullptr && points > 0 &&
                            game::skill_power(skill->text, points).left_hand) {
                            slot = game::Slot::Shield;
                        }
                    }
                    // What was there comes off and goes back in the pack,
                    // its enchantment with it; the new piece's rides on.
                    const auto si = static_cast<std::size_t>(slot);
                    const int worn = who.equipped[si];
                    int width = 1;
                    int height = 1;
                    if (worn > 0) {
                        if (const auto* old = item_stats.at(static_cast<std::size_t>(worn))) {
                            const auto& icon = cache.icon(old->picture);
                            width = std::max(1, game::cells_across(static_cast<int>(icon.width())));
                            height =
                                std::max(1, game::cells_across(static_cast<int>(icon.height())));
                        }
                    }
                    const auto off = power_of_enchant(who.worn_standard[si], who.worn_strength[si],
                                                      who.worn_special[si]);
                    const auto on = power_of_enchant(
                        carried.standard_bonus, carried.standard_strength, carried.special_bonus);
                    const int charges =
                        row->equip_type == data::ItemEquipType::Wand ? row->modifier_2 : 0;
                    if (!game::equip(who, pack, slot, carried.x, carried.y, width, height, off, on,
                                     charges)) {
                        pick_up_message = "No room for the equipped item";
                        pick_up_shown = frame_ms;
                        break;
                    }
                    pick_up_message = who.name + " wears the " + data::cp1252_to_utf8(row->name);
                    pick_up_shown = frame_ms;
                    break;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F5 &&
                       startup.world_active()) {
                const auto state = live.snapshot();
                const bool saved = saves.save(save_slot, state);
                if (smoke_mode == 1 && save_slot == 1)
                    smoke_saved = saved;
                pick_up_message = saved ? "Saved to slot " + std::to_string(save_slot)
                                        : "Could not write the save";
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F6 &&
                       startup.world_active()) {
                // The next slot, with what it holds: same format, numbered
                // files, the map and the day read off the save itself.
                save_slot = save_slot % game::kSaveSlotCount + 1;
                const game::SaveSlotInfo info = saves.inspect(save_slot);
                if (info.loadable()) {
                    pick_up_message = "Slot " + std::to_string(save_slot) + ": " + info.map_name +
                                      ", day " + std::to_string(info.day);
                } else {
                    pick_up_message = "Slot " + std::to_string(save_slot) + ": " + info.message;
                }
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F9 &&
                       startup.world_active()) {
                // Load: back to the saved map, standing where the party stood.
                game::SaveState state;
                const game::SaveSlotInfo info = saves.load(save_slot, state);
                if (!info.loadable() || !apply_save_state(state)) {
                    pick_up_message =
                        info.loadable() ? "The saved map could not be opened" : info.message;
                } else {
                    pick_up_message = "Loaded";
                }
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_U &&
                       shown_pack >= 0) {
                pick_up_message = "Select a usable item";
                pick_up_shown = frame_ms;
                // Drink, eat or read the selected item. The
                // effect is the table's own; what this engine applies of it
                // is the hit- and spell-point cures, and the item is removed
                // or becomes what the table says — an emptied bottle.
                auto& who = party[static_cast<std::size_t>(shown_pack)];
                auto& pack = packs[static_cast<std::size_t>(shown_pack)];
                for (const auto& carried : selected_items(pack)) {
                    // Only consume the book after learning a new spell in a trained school.
                    if (const auto* row = item_stats.at(static_cast<std::size_t>(carried.item_id));
                        row != nullptr && row->equip_type == data::ItemEquipType::Book) {
                        const int spell_id = data::scroll_spell_of(row->modifier_1);
                        const auto* spell = spell_stats.at(static_cast<std::size_t>(spell_id));
                        if (spell == nullptr) {
                            continue;
                        }
                        if (who.max_spell_points <= 0) {
                            pick_up_message = who.name + " cannot learn spells";
                        } else if (!who.can_study(spell->school)) {
                            pick_up_message = who.name + " needs " +
                                              std::string(game::school_skill(spell->school)) +
                                              " Magic";
                        } else if (!who.known_spells.insert(spell_id).second) {
                            pick_up_message =
                                who.name + " already knows " + data::cp1252_to_utf8(spell->name);
                        } else {
                            const auto used = carried;
                            pack.remove(used.x, used.y);
                            pick_up_message =
                                who.name + " learns " + data::cp1252_to_utf8(spell->name);
                        }
                        pick_up_shown = frame_ms;
                        break;
                    }
                    const auto* use = use_items.find(carried.item_id);
                    if (use == nullptr) {
                        continue;
                    }
                    if (use->cure_hit_points > 0) {
                        who.hit_points =
                            std::min(who.max_hit_points, who.hit_points + use->cure_hit_points);
                    }
                    if (use->cure_spell_points > 0) {
                        who.spell_points = std::min(who.max_spell_points,
                                                    who.spell_points + use->cure_spell_points);
                    }
                    // The tables' own temporary amounts and hours; that the
                    // untimed ones last until a rest is this engine's.
                    if (use->temp_stats > 0) {
                        for (auto& bonus : who.temp_attributes) {
                            bonus = std::max(bonus, use->temp_stats);
                        }
                    }
                    if (use->temp_armor > 0) {
                        who.temp_armor = std::max(who.temp_armor, use->temp_armor);
                    }
                    if (use->temp_resistances > 0) {
                        for (auto& bonus : who.temp_resistances) {
                            bonus = std::max(bonus, use->temp_resistances);
                        }
                    }
                    if (use->sets_poison > 0) {
                        who.poisoned = std::max(who.poisoned, use->sets_poison);
                    }
                    if (use->cures_poison) {
                        who.poisoned = 0;
                        if (use->effect.find("all Conditions") != std::string::npos) {
                            who.diseased = 0;
                            who.affliction.clear();
                        }
                    }
                    if (use->buff_hours > 0) {
                        const std::int64_t until =
                            clock.minutes() + static_cast<std::int64_t>(use->buff_hours) * 60;
                        if (use->buff == "Haste") {
                            who.haste_until = until;
                        } else if (use->buff == "Bless") {
                            who.bless_until = until;
                        } else if (use->buff == "Heroism") {
                            who.heroism_until = until;
                        } else if (use->buff == "Stone Skin") {
                            who.stone_skin_until = until;
                        }
                    }
                    pick_up_message = who.name + " \x97 " + data::cp1252_to_utf8(use->name) + ": " +
                                      data::cp1252_to_utf8(use->effect);
                    pick_up_shown = frame_ms;
                    const auto used = carried;  // remove() invalidates the ref
                    if (use->removed_when_used || use->becomes_item > 0) {
                        pack.remove(used.x, used.y);
                        if (use->becomes_item > 0) {
                            (void)pack.place(use->becomes_item, used.x, used.y, used.width,
                                             used.height);
                        }
                    }
                    break;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_M &&
                       shown_pack >= 0) {
                // Pour the first potion into the second, the way the mixing
                // matrix answers: a new potion in the second's cell and an
                // emptied bottle where the first stood, or the explosion the
                // sheet grades — its own fire damage on the mixer, both
                // bottles gone.
                auto& who = party[static_cast<std::size_t>(shown_pack)];
                auto& pack = packs[static_cast<std::size_t>(shown_pack)];
                std::vector<game::PackedItem> known;
                for (const auto& carried : selected_items(pack, true)) {
                    if (use_items.find(carried.item_id) != nullptr && known.size() < 2) {
                        known.push_back(carried);
                    }
                }
                if (known.size() < 2) {
                    pick_up_message = "Mixing takes two things the alchemy knows";
                    pick_up_shown = frame_ms;
                } else {
                    const data::MixResult mixed = use_items.mix(known[0].item_id, known[1].item_id);
                    if (mixed.kind == data::MixKind::None) {
                        pick_up_message = "They do not combine";
                    } else if (mixed.kind == data::MixKind::Item) {
                        const auto* source = use_items.find(known[0].item_id);
                        pack.remove(known[0].x, known[0].y);
                        if (source != nullptr && source->becomes_item > 0) {
                            (void)pack.place(source->becomes_item, known[0].x, known[0].y,
                                             known[0].width, known[0].height);
                        }
                        pack.remove(known[1].x, known[1].y);
                        (void)pack.place(mixed.item_id, known[1].x, known[1].y, known[1].width,
                                         known[1].height);
                        const auto* result = use_items.find(mixed.item_id);
                        pick_up_message =
                            "You mix " + (result != nullptr ? data::cp1252_to_utf8(result->name)
                                                            : std::to_string(mixed.item_id));
                    } else {
                        pack.remove(known[0].x, known[0].y);
                        pack.remove(known[1].x, known[1].y);
                        const auto& grade = data::kExplosionGrades[static_cast<std::size_t>(
                            std::clamp(mixed.explosion_grade, 1, 4) - 1)];
                        if (grade.high > 0) {
                            const int damage =
                                grade.low +
                                static_cast<int>(misc_random.next() %
                                                 static_cast<unsigned>(grade.high - grade.low + 1));
                            who.hit_points = std::max(0, who.hit_points - damage);
                            pick_up_message = "The mixture explodes for " + std::to_string(damage) +
                                              " fire damage";
                        } else {
                            who.hit_points = 0;
                            pick_up_message = "The mixture eradicates " + who.name;
                        }
                    }
                    pick_up_shown = frame_ms;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_I) {
                show_worn = false;
                shown_pack = shown_pack < 0 ? std::max(shown_member, 0) : -1;
                shown_member = -1;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_T &&
                       open_shop < 0 && startup.world_active()) {
                // Stop a passerby: any of the monster table's own civilians
                // — the hostility-zero Peasant rows — within reach.
                if (street_talk >= 0) {
                    greeted_npcs.insert(100000 + street_talk);
                    street_talk = -1;
                    approaches_used.clear();
                    talk_answer.clear();
                } else {
                    const std::size_t who =
                        game::aimed_actor(session, battle, camera.position,
                                          click_ray.value_or(camera.forward()), game::kPartyReach);
                    if (who != game::kNoActor && battle.alive(who)) {
                        const int mid = session.actors[who].monster_id;
                        const auto* row =
                            mid > 0 &&
                                    static_cast<std::size_t>(mid) <= monster_stats.entries().size()
                                ? &monster_stats.entries()[static_cast<std::size_t>(mid) - 1]
                                : nullptr;
                        if (row != nullptr && row->hostility == 0) {
                            street_talk = static_cast<int>(who);
                            street_female = row->picture.find('F') != std::string::npos;
                            street_name = std::string(given_names.name(
                                street_female, static_cast<std::uint32_t>(who + 1) * 2654435761U));
                            approaches_used.clear();
                            talk_answer.clear();
                        }
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 && talking_to >= 0 &&
                       (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT)) {
                const auto people = people_of(*shops_here[static_cast<std::size_t>(open_shop)]);
                const int size = static_cast<int>(people.size());
                if (talking_to < size)
                    greeted_npcs.insert(people[static_cast<std::size_t>(talking_to)].npc_id);
                talking_to =
                    size == 0 ? -1
                              : (talking_to + size + (event.key.key == SDLK_RIGHT ? 1 : -1)) % size;
                talk_answer.clear();
                approaches_used.clear();
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_T &&
                       open_shop >= 0) {
                // Talk to whoever the NPC table puts in this establishment.
                if (talking_to >= 0) {
                    const auto met = people_of(*shops_here[static_cast<std::size_t>(open_shop)]);
                    if (talking_to < static_cast<int>(met.size())) {
                        greeted_npcs.insert(met[static_cast<std::size_t>(talking_to)].npc_id);
                    }
                }
                talking_to =
                    talking_to >= 0 ||
                            people_of(*shops_here[static_cast<std::size_t>(open_shop)]).empty()
                        ? -1
                        : 0;
                talk_answer.clear();
                approaches_used.clear();
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_B &&
                       open_shop >= 0) {
                open_shop = -1;
                talking_to = -1;
                shop_said.clear();
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 &&
                       event.key.key == SDLK_F) {
                // Mend what monsters broke: half the item's value per piece,
                // said with the merchant table's own Repair line. The price
                // is this engine's. `inferred`
                // A hired smith mends weapons and an armorer the rest,
                // free, before any bill is drawn up: their rows' own
                // "unlimited repair".
                bool smith = false, armorer = false;
                for (const auto& h : hirelings) {
                    smith = smith || h.benefit.repairs_weapons;
                    armorer = armorer || h.benefit.repairs_armor;
                }
                int mended = 0;
                for (auto& member : party) {
                    for (std::size_t slot = 0; slot < game::kSlotCount; ++slot) {
                        if (!member.equipped_broken[slot]) {
                            continue;
                        }
                        const bool weapon = slot == static_cast<std::size_t>(game::Slot::Weapon);
                        if ((weapon && smith) || (!weapon && armorer)) {
                            member.equipped_broken[slot] = false;
                            ++mended;
                        }
                    }
                }
                // What the smith asks, less what the party's own Repair
                // Item skill saves — weighted 120% by the executable's
                // table for skill id 23, one percent off the bill a point.
                int repair_points = 0;
                for (const auto& member : party) {
                    if (const auto it = member.skills.find("Repair"); it != member.skills.end()) {
                        repair_points = std::max(repair_points, game::weighted_repair(it->second));
                    }
                }
                const int repair_off = std::min(50, repair_points);
                int bill = 0;
                for (const auto& member : party) {
                    for (std::size_t slot = 0; slot < game::kSlotCount; ++slot) {
                        if (member.equipped_broken[slot] && member.equipped[slot] > 0) {
                            const auto* row =
                                item_stats.at(static_cast<std::size_t>(member.equipped[slot]));
                            bill += row != nullptr ? std::max(1, row->value / 2) : 1;
                        }
                    }
                }
                bill -= bill * repair_off / 100;
                if (mended > 0 && bill == 0) {
                    shop_said = "Your followers see to the repairs.";
                } else if (bill == 0) {
                    shop_said = "Nothing here is broken.";
                } else if (bill > gold) {
                    shop_said = "Repairs would cost " + std::to_string(bill) + " gold.";
                } else {
                    gold -= bill;
                    for (auto& member : party) {
                        member.equipped_broken.fill(false);
                    }
                    shop_said = std::string(
                        game::merchant_line(merchant_words, data::MerchantAction::Repair, true));
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && active == Panel::World &&
                       !event.key.repeat && event.key.key == SDLK_PERIOD && live.wait_turn()) {
                pick_up_message = "The party waits one turn";
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && active == Panel::World &&
                       !event.key.repeat &&
                       (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)) {
                // The original's own toggle: the fight in turns.
                turn_based = !turn_based;
                pick_up_message = turn_based ? "The world holds its breath: turn-based"
                                             : "Time flows again: real-time";
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop < 0 &&
                       event.key.key == SDLK_J && startup.world_active()) {
                show_journal = !show_journal;
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 &&
                       event.key.key == SDLK_J) {
                // Join the guild whose counter this is, gaining its own
                // "Joined the ... Guild" award — worn on the sheet like any
                // honor, and the key the shelves ask for.
                const auto& shop = *shops_here[static_cast<std::size_t>(open_shop)];
                const game::GuildStock guild = game::parse_guild_stock(shop.stock_a);
                const int dues_award =
                    guild.empty() ? 0 : game::guild_award_of(guild.school, award_texts);
                if (dues_award == 0) {
                    shop_said = "This counter has no rolls to sign.";
                } else if (script_state.awards.contains(dues_award)) {
                    shop_said = "The party already belongs.";
                } else if (gold < game::guild_dues(shop)) {
                    shop_said =
                        "Joining costs " + std::to_string(game::guild_dues(shop)) + " gold.";
                } else {
                    gold -= game::guild_dues(shop);
                    script_state.awards.insert(dues_award);
                    promoted_awards.insert(dues_award);
                    shop_said = "Welcome to the guild.";
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 &&
                       event.key.key == SDLK_Y) {
                // Have the counter name what the party could not: every
                // unknown thing in the packs, a tenth of its value each —
                // the price is this engine's, the words the merchant
                // table's own Identify line.
                int bill = 0;
                for (const auto& pack : packs) {
                    for (const auto& carried : pack.items()) {
                        const auto* row = item_stats.at(static_cast<std::size_t>(carried.item_id));
                        if (!carried.identified && row != nullptr) {
                            bill += std::max(1, row->value / 10);
                        }
                    }
                }
                if (bill == 0) {
                    shop_said = "Nothing here is a mystery.";
                } else if (bill > gold) {
                    shop_said = "Naming it all would cost " + std::to_string(bill) + " gold.";
                } else {
                    gold -= bill;
                    for (auto& pack : packs) {
                        for (const auto& carried : pack.items()) {
                            if (!carried.identified) {
                                (void)pack.identify_at(carried.x, carried.y);
                            }
                        }
                    }
                    shop_said = std::string(
                        game::merchant_line(merchant_words, data::MerchantAction::Identify, true));
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 &&
                       event.key.key == SDLK_S) {
                // Sell the chosen thing when a pack is open — the cursor's
                // cell — else the first thing anyone carries. The counter's
                // offer is bent by the party's Merchant the same way its
                // asking prices are; the bend never passes the item's value.
                const auto sell_from = [&](game::Pack& pack, const game::PackedItem& carried) {
                    const auto* row = item_stats.at(static_cast<std::size_t>(carried.item_id));
                    if (row == nullptr) {
                        return false;
                    }
                    const int offer = game::offer_price(*row);
                    const int sweet = row->value - offer;
                    const int best =
                        std::min(row->value, offer + sweet * (row->value - haggled(row->value)) /
                                                         std::max(1, row->value));
                    gold += best;
                    pack.remove(carried.x, carried.y);
                    shop_said = std::string(
                        game::merchant_line(merchant_words, data::MerchantAction::Sell, true));
                    return true;
                };
                if (shown_pack >= 0) {
                    auto& pack = packs[static_cast<std::size_t>(shown_pack)];
                    if (const auto* under = pack.at(pack_cursor_x, pack_cursor_y);
                        under != nullptr) {
                        const auto chosen = *under;
                        (void)sell_from(pack, chosen);
                    } else {
                        shop_said = "Nothing under the cursor to sell.";
                    }
                } else {
                    for (auto& pack : packs) {
                        if (pack.empty()) {
                            continue;
                        }
                        const auto carried = pack.items().front();
                        if (sell_from(pack, carried)) {
                            break;
                        }
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && active == Panel::Directory &&
                       (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT)) {
                directory_page =
                    std::clamp(directory_page + (event.key.key == SDLK_LEFT ? -1 : 1), 0,
                               std::max(0, (static_cast<int>(shops_here.size()) - 1) / 9));
            } else if (event.type == SDL_EVENT_KEY_DOWN && show_journal &&
                       (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT)) {
                journal_page = 1 - journal_page;
            } else if (event.type == SDL_EVENT_KEY_DOWN && shown_member >= 0 && shown_pack < 0 &&
                       open_shop < 0 &&
                       (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT)) {
                select_page((sheet_page + (event.key.key == SDLK_LEFT ? 3 : 1)) % 4);
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 && talking_to < 0 &&
                       shown_pack < 0 &&
                       (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) &&
                       (shops_here[static_cast<std::size_t>(open_shop)]->type == "Town Hall" ||
                        shops_here[static_cast<std::size_t>(open_shop)]->type == "City Council")) {
                if (const auto transfer =
                        live.council_event(shops_here[static_cast<std::size_t>(open_shop)]->id)) {
                    queued_script = game::ScriptContinuation{
                        session.file_name, *transfer, -1, false, false, {}};
                } else if (const auto* head = bounty_of(); head != nullptr &&
                                                           bounty_month_paid != bounty_month() &&
                                                           kills_this_month.contains(head->id)) {
                    const int purse = head->level * 100;
                    gold += purse;
                    bounty_month_paid = bounty_month();
                    script_state.awards.insert(81);
                    script_state.variables[239] += 1;
                    shop_said = "The clerk counts out " + std::to_string(purse) +
                                " gold and records the deed.";
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 && talking_to < 0 &&
                       shown_pack < 0 &&
                       (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) &&
                       !entrance_map_of(*shops_here[static_cast<std::size_t>(open_shop)]).empty()) {
                // Through the mouth of the dungeon.
                const std::string inside =
                    entrance_map_of(*shops_here[static_cast<std::size_t>(open_shop)]);
                open_shop = -1;
                talking_to = -1;
                shop_said.clear();
                ambient.stop_room();
                if (open_map(inside)) {
                    live.arrive_at_start();
                    pick_up_message = "The party descends";
                    pick_up_shown = frame_ms;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && open_shop >= 0 && talking_to < 0 &&
                       shown_pack < 0 &&
                       (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT ||
                        event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) {
                // The shelf browsed by eye: arrows walk the grid, Enter
                // buys what the border holds — through the same digit path.
                const int count = static_cast<int>(std::min<std::size_t>(shop_stock.size(), 9));
                if (count > 0) {
                    const int step = event.key.key == SDLK_LEFT    ? -1
                                     : event.key.key == SDLK_RIGHT ? 1
                                     : event.key.key == SDLK_UP    ? -3
                                                                   : 3;
                    shop_pick = ((shop_pick + step) % count + count) % count;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key >= SDLK_1 &&
                       event.key.key <= SDLK_9 && !porting && !beaconing && !rest_screen &&
                       (active != Panel::Talk || event.key.key < SDLK_5)) {
                const int chosen = static_cast<int>(event.key.key - SDLK_1) +
                                   (active == Panel::Directory ? 9 * directory_page : 0);
                if (shown_pack >= 0) {
                    if (chosen < 4)
                        shown_pack = chosen;
                    continue;
                }
                // Held shift over a numbered skill buys its next rung from
                // the teacher, at the teacher's own price — 2000 gold for
                // expert, 5000 for master, and the bits it sets are the ones
                // `0x4969e4` sets. The rung is bought with the party's purse,
                // not with the sheet's skill points, which buy only the
                // number beneath it.
                if (const bool shifted = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
                    shifted && shown_member >= 0 && chosen >= 4 && chosen < 9) {
                    auto& who = party[static_cast<std::size_t>(shown_member)];
                    int index = chosen - 4;
                    for (const auto& [skill, packed] : who.skills) {
                        if (index-- != 0) {
                            continue;
                        }
                        const int slot = game::skill_id(skill);
                        const int want = game::skill_rank(packed) + 1;
                        // A rung is bought at a door that teaches that skill:
                        // a guild its own school, a shop what it sells. With
                        // no counter open there is no one to ask.
                        if (open_shop < 0 ||
                            !game::teaches_skill(*shops_here[static_cast<std::size_t>(open_shop)],
                                                 slot, item_stats, shop_stock)) {
                            shop_said = "No one here teaches " + skill + ".";
                            break;
                        }
                        switch (game::buy_rank(who, slot, want, gold)) {
                        case game::TeachRefusal::None:
                            shop_said =
                                who.name + " is taught to " +
                                std::string(game::kRankNames[static_cast<std::size_t>(want)]) +
                                " in " + skill;
                            break;
                        case game::TeachRefusal::TooPoor:
                            shop_said =
                                "That costs " + std::to_string(game::teach_price(want)) + " gold.";
                            break;
                        case game::TeachRefusal::NotNextRung:
                            shop_said = who.name + " has nothing left to learn in " + skill;
                            break;
                        default:
                            shop_said = "No one here teaches " + skill + " to a " + who.class_name;
                            break;
                        }
                        break;
                    }
                    break;
                }
                if (talking_to >= 0) {
                    // Ask about one of the three things this person knows.
                    // A topic the global script defines is a quest: walk it,
                    // and the event itself decides what is said, paid and
                    // taken — the letter is handed over and the purse fills.
                    const auto here = people_of(*shops_here[static_cast<std::size_t>(open_shop)]);
                    if (talking_to < static_cast<int>(here.size())) {
                        const auto person = here[static_cast<std::size_t>(talking_to)];
                        const int id =
                            game::topic_id(person, dialogue, static_cast<std::size_t>(chosen));
                        talk_answer.clear();
                        if (id > 0 && global_script.defines(static_cast<std::uint16_t>(id))) {
                            queued_script = game::ScriptContinuation{
                                session.file_name,
                                static_cast<std::uint16_t>(id),
                                -1,
                                true,
                                true,
                                {},
                            };
                        }
                        if (talk_answer.empty()) {
                            talk_answer = game::topic_answer(person, dialogue,
                                                             static_cast<std::size_t>(chosen));
                        }
                    }
                } else if (open_shop >= 0 &&
                           shops_here[static_cast<std::size_t>(open_shop)]->type == "Tavern" &&
                           chosen < 4) {
                    shop_said = live.tavern_service(
                        *shops_here[static_cast<std::size_t>(open_shop)], chosen, rumors);
                } else if (open_shop >= 0 &&
                           game::is_temple(*shops_here[static_cast<std::size_t>(open_shop)]) &&
                           chosen < 5) {
                    // The two verbs the temple's own row names. What a heal
                    // restores — everything this engine tracks — and what a
                    // donation earns — an hour of Bless — are this engine's.
                    const auto& shop = *shops_here[static_cast<std::size_t>(open_shop)];
                    const int price = game::heal_price(shop);
                    if (chosen == 4) {
                        if (gold >= price) {
                            reputation += 2;  // charity betters the name; the price is ours
                            gold -= price;
                            for (auto& member : party) {
                                member.bless_until =
                                    std::max(member.bless_until, clock.minutes() + 60);
                            }
                            shop_said = "The healer blesses your generosity.";
                        } else {
                            shop_said = "Even a donation takes gold.";
                        }
                    } else {
                        auto& who = party[static_cast<std::size_t>(chosen)];
                        const bool needs = who.hit_points < who.max_hit_points ||
                                           who.spell_points < who.max_spell_points ||
                                           who.poisoned > 0 || who.diseased > 0 ||
                                           !who.affliction.empty();
                        // The stock cell's own ceiling: a temple that lists
                        // "No Dead" sends the corpse elsewhere.
                        const game::TempleService service = game::temple_service(shop);
                        if (!needs) {
                            shop_said = who.name + " needs no healing.";
                        } else if (who.dead() && !service.heals_dead) {
                            shop_said = "This temple cannot raise the dead.";
                        } else if (gold < price) {
                            shop_said = "You cannot afford the healing.";
                        } else {
                            gold -= price;
                            who.hit_points = who.max_hit_points;
                            who.spell_points = who.max_spell_points;
                            who.poisoned = 0;
                            who.diseased = 0;
                            who.affliction.clear();
                            shop_said = who.name + " is made whole.";
                        }
                    }
                } else if (open_shop >= 0 &&
                           game::is_bank(*shops_here[static_cast<std::size_t>(open_shop)]) &&
                           chosen < 4) {
                    // The sheet's own two verbs, in two sizes each.
                    const int amounts[4] = {std::min(100, gold), gold, std::min(100, bank_gold),
                                            bank_gold};
                    const int moved = amounts[chosen];
                    if (chosen < 2) {
                        gold -= moved;
                        bank_gold += moved;
                        shop_said = moved > 0 ? "Deposited " + std::to_string(moved) + " gold."
                                              : "You have nothing to deposit.";
                    } else {
                        bank_gold -= moved;
                        gold += moved;
                        shop_said = moved > 0 ? "Withdrew " + std::to_string(moved) + " gold."
                                              : "The vault holds nothing of yours.";
                    }
                } else if (open_shop >= 0 &&
                           game::is_training(*shops_here[static_cast<std::size_t>(open_shop)]) &&
                           chosen < 4) {
                    // Train, if the hall teaches that high, the experience is
                    // earned, and the fee fits.
                    const auto& shop = *shops_here[static_cast<std::size_t>(open_shop)];
                    auto& who = party[static_cast<std::size_t>(chosen)];
                    const game::TrainingOffer offer = game::training_offer(shop, who);
                    if (offer.to_level == 0) {
                        shop_said = who.name + " is beyond this hall's teaching.";
                    } else if (offer.experience_needed > 0) {
                        shop_said = who.name + " has not earned it yet.";
                    } else if (offer.cost > gold) {
                        shop_said = "You cannot afford the training.";
                    } else {
                        gold -= offer.cost;
                        // The class tables carry what the level is worth,
                        // so the prose no longer needs reading for it.
                        game::train(who);
                        shop_said = who.name + " reaches level " + std::to_string(who.level) + ".";
                        speak(who, 20);  // line 20: the trained word
                    }
                } else if (open_shop >= 0 &&
                           game::is_travel(*shops_here[static_cast<std::size_t>(open_shop)])) {
                    // Ride, if today is a departure day and the fare fits.
                    const auto& shop = *shops_here[static_cast<std::size_t>(open_shop)];
                    const auto routes = game::routes_of(shop, map_stats);
                    if (static_cast<std::size_t>(chosen) < routes.size()) {
                        const auto route = routes[static_cast<std::size_t>(chosen)];
                        const int fare = game::fare_of(shop);
                        if (!route.leaves_on(clock.day())) {
                            shop_said = "Nothing leaves for " + route.destination + " today.";
                        } else if (fare > gold) {
                            shop_said = "You cannot afford the fare.";
                        } else {
                            // A guide shaves land routes, a sailor sea ones,
                            // never below the minimum their own rows state.
                            const bool boat = shop.type == "Boats";
                            int shaved = 0;
                            for (const auto& h : hirelings) {
                                shaved = std::max(shaved, boat ? h.benefit.boat_days_faster
                                                               : h.benefit.coach_days_faster);
                            }
                            const int days = std::max(1, route.days - shaved);
                            if (open_map(route.map_file, true, {fare, days})) {
                                live.arrive_at_start();
                                camera.yaw = 0.6f;
                                camera.pitch = -0.3f;
                                pick_up_message = "After " + std::to_string(days) +
                                                  (days == 1 ? " day" : " days") +
                                                  " you arrive in " + session.title();
                                pick_up_shown = frame_ms;
                            } else {
                                shop_said =
                                    "Travel cancelled. The destination could not be opened.";
                            }
                        }
                    }
                } else if (open_shop >= 0) {
                    // Buy, if the purse and somebody's pack allow it.
                    if (static_cast<std::size_t>(chosen) < shop_stock.size()) {
                        const auto& offered = shop_stock[static_cast<std::size_t>(chosen)];
                        const auto* row = item_stats.at(static_cast<std::size_t>(offered.item_id));
                        const int price = haggled(offered.price);
                        // A guild's shelves serve members: the school's own
                        // "Joined the ... Guild" award, or no sale.
                        const game::GuildStock guild = game::parse_guild_stock(
                            shops_here[static_cast<std::size_t>(open_shop)]->stock_a);
                        if (!guild.empty()) {
                            const int dues_award = game::guild_award_of(guild.school, award_texts);
                            if (dues_award > 0 && !script_state.awards.contains(dues_award)) {
                                shop_said = "Members only. J joins the guild for " +
                                            std::to_string(game::guild_dues(
                                                *shops_here[static_cast<std::size_t>(open_shop)])) +
                                            " gold.";
                                break;
                            }
                        }
                        const bool affordable = row != nullptr && price <= gold;
                        bool carried = false;
                        if (affordable) {
                            const render::Texture& icon = cache.icon(row->picture);
                            const int w =
                                std::max(1, game::cells_across(static_cast<int>(icon.width())));
                            const int h =
                                std::max(1, game::cells_across(static_cast<int>(icon.height())));
                            for (auto& pack : packs) {
                                if (pack.add(offered.item_id, w, h, true, offered.standard_bonus,
                                             offered.standard_strength, offered.special_bonus)) {
                                    carried = true;
                                    break;
                                }
                            }
                        }
                        if (carried) {
                            gold -= price;
                            shop_stock.erase(shop_stock.begin() + chosen);
                            shop_pick = std::min(
                                shop_pick, std::max(0, static_cast<int>(shop_stock.size()) - 1));
                        }
                        game::Speech counter;
                        counter.speaker = data::cp1252_to_utf8(
                            shops_here[static_cast<std::size_t>(open_shop)]->proprietor);
                        counter.listener = party[0].name;
                        counter.listener_is_female = game::face_is_female(party[0].face);
                        counter.hour = clock.hour();
                        counter.title = shops_here[static_cast<std::size_t>(open_shop)]->title;
                        counter.item =
                            row == nullptr ? std::string{} : data::cp1252_to_utf8(row->name);
                        counter.asking = row == nullptr ? 0 : row->value;
                        counter.offered = price;
                        shop_said = game::substitute(game::merchant_line(merchant_words,
                                                                         data::MerchantAction::Buy,
                                                                         affordable),
                                                     counter, interface_words);
                    }
                } else if (show_directory && chosen < static_cast<int>(shops_here.size())) {
                    // The opens/closes columns finally bar the door: a shut
                    // counter names its hours instead of trading.
                    const auto& shop = *shops_here[static_cast<std::size_t>(chosen)];
                    show_directory = false;
                    if (!clock.open(shop.opens, shop.closes)) {
                        pick_up_message = data::cp1252_to_utf8(shop.name) + " is closed; open " +
                                          std::to_string(shop.opens) + " to " +
                                          std::to_string(shop.closes);
                        pick_up_shown = frame_ms;
                    } else {
                        const auto audience = live.audience(shop.id);
                        const auto room = std::ranges::find_if(
                            shops_here, [&](const auto* b) { return b->id == audience; });
                        open_shop = room == shops_here.end()
                                        ? chosen
                                        : static_cast<int>(room - shops_here.begin());
                        talking_to = -1;
                        shop_stock =
                            stock_for(shop, static_cast<std::uint32_t>(shop.id) * 2654435761U);
                        shop_said.clear();
                        if (const int visited = live.survey_stable(shop.id); visited > 0)
                            shop_said =
                                "Prices recorded at " + std::to_string(visited) + " of 9 stables";
                    }
                } else if (shown_member >= 0 && chosen >= 4 && chosen < 9) {
                    raise_skill(chosen - 4);
                } else if (shown_member >= 0 && chosen < 4) {
                    shown_member = chosen;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_X &&
                       shown_member < 0 && shown_pack < 0 && open_shop < 0) {
                // Read the first spell scroll anyone carries: its own spell,
                // cast once at normal mastery, then the paper is spent. Who
                // reads it and at what skill the scaling part rolls — the
                // first character standing, at their level — is this
                // engine's. `inferred`
                bool read = false;
                // A drawn wand goes first: its row's S-number is the spell,
                // "you must equip it" its own instruction, and a charge
                // burns per cast.
                for (std::size_t who = 0; who < party.size() && !read; ++who) {
                    if (!party[who].can_act() || party[who].afraid()) {
                        continue;
                    }
                    const auto wi = static_cast<std::size_t>(game::Slot::Weapon);
                    const int held = party[who].equipped[wi];
                    const auto* row =
                        held > 0 ? item_stats.at(static_cast<std::size_t>(held)) : nullptr;
                    if (row == nullptr || row->equip_type != data::ItemEquipType::Wand) {
                        continue;
                    }
                    if (party[who].worn_charges[wi] <= 0) {
                        pick_up_message = "The wand is spent";
                        pick_up_shown = frame_ms;
                        read = true;
                        break;
                    }
                    const int spell_id = data::scroll_spell_of(row->modifier_1);
                    const auto* spell = spell_stats.at(static_cast<std::size_t>(spell_id));
                    if (spell == nullptr) {
                        continue;
                    }
                    const data::SpellEffect effect = data::parse_spell_effect(*spell, 0);
                    std::string what;
                    if (std::string lifted = cure_with(*spell, spell_skill_of(party[who], *spell));
                        !lifted.empty()) {
                        what = party[who].name + " waves the wand: " + lifted;
                    } else if (!effect.damage.empty() || !effect.damage_per_skill.empty()) {
                        const std::size_t target =
                            game::aimed_actor(session, battle, camera.position, camera.forward(),
                                              game::kMissileRange);
                        if (target == game::kNoActor) {
                            pick_up_message = "Nothing in reach to cast at";
                            pick_up_shown = frame_ms;
                            read = true;
                            break;
                        }
                        data::SpellRange wand_flat;
                        data::SpellRange wand_scaled;
                        const int wand_skill = spell_skill_of(party[who], *spell);
                        const bool wand_traced = game::traced_damage_ranges(spell_id, wand_skill,
                                                                            wand_flat, wand_scaled);
                        what = battle.smite(target, wand_traced ? wand_flat : effect.damage,
                                            wand_traced ? wand_scaled : effect.damage_per_skill,
                                            wand_skill, spell->element, party[who].name, session,
                                            monster_stats, item_stats, random_items,
                                            standard_bonuses, special_bonuses);
                    } else if (const auto lays = condition_of(spell_id)) {
                        const std::size_t single =
                            game::aimed_actor(session, battle, camera.position, camera.forward(),
                                              game::kMissileRange);
                        const int seconds = data::parse_spell_duration(*spell, 0).minutes(
                                                spell_skill_of(party[who], *spell)) *
                                            60;
                        if (single != game::kNoActor &&
                            battle.afflict(single, lays->first, static_cast<float>(seconds))) {
                            what = party[who].name +
                                   " waves the wand: " + data::cp1252_to_utf8(spell->name) +
                                   " takes hold";
                        } else {
                            pick_up_message = "Nothing in reach to cast at";
                            pick_up_shown = frame_ms;
                            read = true;
                            break;
                        }
                    } else {
                        continue;  // a wand of something this slice cannot cast
                    }
                    --party[who].worn_charges[wi];
                    ambient.play_spell(spell_id);
                    pick_up_message = std::move(what);
                    pick_up_shown = frame_ms;
                    pending_round = turn_based;
                    read = true;
                }
                for (std::size_t who = 0; who < packs.size() && !read; ++who) {
                    if (!party[who].can_act()) {
                        continue;
                    }
                    for (const auto& carried : packs[who].items()) {
                        const auto* row = item_stats.at(static_cast<std::size_t>(carried.item_id));
                        if (row == nullptr || row->equip_type != data::ItemEquipType::SpellScroll) {
                            continue;
                        }
                        const int spell_id = data::scroll_spell_of(row->modifier_1);
                        const auto* spell = spell_stats.at(static_cast<std::size_t>(spell_id));
                        if (spell == nullptr) {
                            continue;
                        }
                        const data::SpellEffect effect = data::parse_spell_effect(*spell, 0);
                        std::string what;
                        if (!effect.heal.empty() || game::traced_heal(spell_id, 0, 0) > 0) {
                            // The most wounded standing character drinks it in.
                            std::size_t worst = who;
                            int missing = -1;
                            for (std::size_t i = 0; i < party.size(); ++i) {
                                const int gap = party[i].max_hit_points - party[i].hit_points;
                                if (party[i].hit_points > 0 && gap > missing) {
                                    missing = gap;
                                    worst = i;
                                }
                            }
                            speak(party[worst], 24);  // line 24: the drink's word
                            // A scroll casts at no skill and normal rank, so
                            // the traced spells give their floor.
                            const std::string mended =
                                pour_heal(spell_id, heal_amount(*spell, effect, 0, 0), worst);
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name) +
                                   ": " + mended + " is healed";
                        } else if (!effect.damage.empty() || !effect.damage_per_skill.empty()) {
                            const std::size_t target =
                                game::aimed_actor(session, battle, camera.position,
                                                  camera.forward(), game::kPartyReach);
                            if (target == game::kNoActor) {
                                pick_up_message = "Nothing in reach to cast at";
                                pick_up_shown = frame_ms;
                                read = true;  // keep the scroll: nothing was cast
                                break;
                            }
                            // The executable's own dice for this spell, when
                            // it has a case; the prose only when it does not.
                            data::SpellRange traced_flat;
                            data::SpellRange traced_scaled;
                            const int held_skill = spell_skill_of(party[who], *spell);
                            const bool traced = game::traced_damage_ranges(
                                spell_id, held_skill, traced_flat, traced_scaled);
                            what = battle.smite(target, traced ? traced_flat : effect.damage,
                                                traced ? traced_scaled : effect.damage_per_skill,
                                                held_skill, spell->element, party[who].name,
                                                session, monster_stats, item_stats, random_items,
                                                standard_bonuses, special_bonuses);
                        } else if (std::string lifted =
                                       cure_with(*spell, spell_skill_of(party[who], *spell));
                                   !lifted.empty()) {
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name) +
                                   ": " + lifted;
                        } else if (live.apply_sight_spell(spell_id,
                                                          spell_skill_of(party[who], *spell), 0)) {
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name);
                        } else if (spell_id == 33) {
                            // Lloyd's Beacon: the rank cell's own count and
                            // decay — "3 Beacons, decays in 1 day per point
                            // of skill" — then a list, place or recall.
                            const int points = spell_skill_of(party[who], *spell);
                            const int rank = game::rank_of(points);
                            const std::string_view cell = rank >= 2   ? spell->master
                                                          : rank == 1 ? spell->expert
                                                                      : spell->normal;
                            beacon_capacity =
                                std::max(1, data::parse_int(cell.substr(0, cell.find(' ')), 1));
                            const std::size_t decays = cell.find("decays in");
                            beacon_decay =
                                decays == std::string_view::npos
                                    ? static_cast<std::int64_t>(points) * game::kMinutesPerHour
                                    : data::parse_duration_text(cell.substr(decays + 9))
                                          .minutes(points);
                            std::erase_if(beacons, [&](const Beacon& b) {
                                return clock.minutes() >= b.until;
                            });
                            beaconing = true;
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name) +
                                   ": the beacons answer";
                        } else if (spell_id == 21) {
                            // Fly, "only works outdoors", for its rank
                            // cell's own minutes per point of skill.
                            if (!session.outdoor()) {
                                pick_up_message = "Fly only works outdoors";
                                pick_up_shown = frame_ms;
                                read = true;
                                break;
                            }
                            const int minutes = data::parse_spell_duration(*spell, 0).minutes(
                                spell_skill_of(party[who], *spell));
                            fly_until = std::max(fly_until, clock.minutes() + minutes);
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name) +
                                   ": the party takes to the air";
                        } else if (spell_id == 31) {
                            // Town Portal, "a 10% chance per point of Water
                            // Magic skill of working", "to the last town
                            // visited" at this normal-rank cast.
                            const int chance = spell_skill_of(party[who], *spell) * 10;
                            if (visited_towns.empty()) {
                                pick_up_message = "The portal finds no town to open on";
                                pick_up_shown = frame_ms;
                                read = true;  // keep the scroll: nothing was cast
                                break;
                            }
                            if (static_cast<int>(misc_random.next() % 100) >= chance) {
                                what = "The portal fizzles";
                            } else {
                                const std::string town = visited_towns.back();
                                packs[who].remove(carried.x, carried.y);
                                pick_up_message = "The portal opens";
                                pick_up_shown = frame_ms;
                                if (open_map(town)) {
                                    live.arrive_at_start();
                                    camera.yaw = 0.6f;
                                    camera.pitch = -0.3f;
                                }
                                read = true;
                                break;
                            }
                        } else if (const auto lays = condition_of(spell_id)) {
                            // Its written minutes per point of skill, on the
                            // fight's own clock.
                            const int seconds = data::parse_spell_duration(*spell, 0).minutes(
                                                    spell_skill_of(party[who], *spell)) *
                                                60;
                            std::size_t touched = 0;
                            if (lays->second) {
                                // Everything in the caster's sight; how far
                                // sight reaches is this engine's own.
                                for (std::size_t a = 0; a < session.actors.size(); ++a) {
                                    if (!battle.alive(a)) {
                                        continue;
                                    }
                                    const auto& at = session.actors[a].position;
                                    const float dx = at.x - camera.position.x;
                                    const float dz = at.z - camera.position.z;
                                    if (dx * dx + dz * dz > 2048.0f * 2048.0f) {
                                        continue;
                                    }
                                    if (looks_undead(session.actors[a].name)) {
                                        continue;
                                    }
                                    touched +=
                                        battle.afflict(a, lays->first, static_cast<float>(seconds))
                                            ? 1
                                            : 0;
                                }
                            } else {
                                const std::size_t single =
                                    game::aimed_actor(session, battle, camera.position,
                                                      camera.forward(), game::kPartyReach);
                                if (single != game::kNoActor) {
                                    touched += battle.afflict(single, lays->first,
                                                              static_cast<float>(seconds))
                                                   ? 1
                                                   : 0;
                                }
                            }
                            if (touched == 0) {
                                pick_up_message = "Nothing in reach to cast at";
                                pick_up_shown = frame_ms;
                                read = true;  // keep the scroll: nothing was cast
                                break;
                            }
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name) +
                                   ": " + data::cp1252_to_utf8(spell->name) + " takes " +
                                   std::to_string(touched) +
                                   (touched == 1 ? " creature" : " creatures");
                        } else if (apply_buff(*spell, party[who], party[who].level)) {
                            what = party[who].name + " reads " + data::cp1252_to_utf8(row->name) +
                                   ": " + data::cp1252_to_utf8(spell->name) +
                                   " for its written time";
                        } else {
                            continue;  // a spell this slice cannot cast yet
                        }
                        packs[who].remove(carried.x, carried.y);
                        ambient.play_spell(spell_id);
                        pick_up_message = std::move(what);
                        pick_up_shown = frame_ms;
                        read = true;
                        break;
                    }
                }
                pending_round = pending_round || (turn_based && read);
                if (!read) {
                    pick_up_message = "Nobody carries a castable scroll";
                    pick_up_shown = frame_ms;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && street_talk >= 0 && open_shop < 0 &&
                       event.key.key >= SDLK_5 && event.key.key <= SDLK_7) {
                // The same three levers, on whoever was stopped: the
                // Peasant personality answers in its own wording.
                const auto* personality = personalities.find("Peasant");
                const int which = static_cast<int>(event.key.key - SDLK_5);
                const game::Speech who{street_name, party[0].name,
                                       game::face_is_female(party[0].face), clock.hour()};
                const auto say = [&](int number) {
                    return personality != nullptr
                               ? game::substitute(data::cp1252_to_utf8(
                                                      std::string(personality->message(number))),
                                                  who, interface_words)
                               : std::string{};
                };
                if (approaches_used.contains(which)) {
                    talk_answer = say(3 + which);
                    if (talk_answer.empty()) {
                        talk_answer = "They have nothing more to say to that.";
                    }
                } else if (which == 1 && gold < 50) {
                    talk_answer = "The party cannot spare a bribe.";
                } else {
                    approaches_used.insert(which);
                    if (which == 1) {
                        gold -= 50;
                    }
                    if (which == 2) {
                        reputation -= 1;
                    }
                    const bool taken =
                        personality != nullptr &&
                        personality->allows_approach(static_cast<data::NpcApproach>(which));
                    if (taken) {
                        talk_answer = say(19 + which * 2);
                        if (!rumors.entries().empty()) {
                            const auto& rumor =
                                rumors.entries()[misc_random.next() % rumors.entries().size()];
                            talk_answer += (talk_answer.empty() ? "" : "  ") +
                                           data::cp1252_to_utf8(rumor.text);
                        }
                    } else {
                        talk_answer = say(20 + which * 2);
                        if (talk_answer.empty()) {
                            talk_answer = "They are unmoved.";
                        }
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && talking_to >= 0 && open_shop >= 0 &&
                       event.key.key >= SDLK_5 && event.key.key <= SDLK_7) {
                // Beg, bribe or threaten, answered in the personality's own
                // phrasing: 19/21/23 accept, 20/22/24 refuse, 3/4/5 for
                // asking twice. What a success coaxes — a rumor off the
                // news table — and the fifty-gold bribe are the engine's.
                const auto here = people_of(*shops_here[static_cast<std::size_t>(open_shop)]);
                if (talking_to < static_cast<int>(here.size())) {
                    const auto person = here[static_cast<std::size_t>(talking_to)];
                    const auto* personality = personalities.find(person.personality);
                    const int which = static_cast<int>(event.key.key - SDLK_5);
                    const game::Speech who{person.name, party[0].name,
                                           game::face_is_female(party[0].face), clock.hour()};
                    const auto say = [&](int number) {
                        return personality != nullptr
                                   ? game::substitute(data::cp1252_to_utf8(std::string(
                                                          personality->message(number))),
                                                      who, interface_words)
                                   : std::string{};
                    };
                    if (approaches_used.contains(which)) {
                        talk_answer = say(3 + which);
                        if (talk_answer.empty()) {
                            talk_answer = "They have nothing more to say to that.";
                        }
                    } else if (which == 1 && gold < 50) {
                        talk_answer = "The party cannot spare a bribe.";
                    } else {
                        approaches_used.insert(which);
                        if (which == 1) {
                            gold -= 50;
                        }
                        if (which == 2) {
                            reputation -= 1;  // a threat sours the name; ours
                        }
                        const bool taken =
                            personality != nullptr &&
                            personality->allows_approach(static_cast<data::NpcApproach>(which));
                        if (taken) {
                            talk_answer = say(19 + which * 2);
                            if (!rumors.entries().empty()) {
                                const auto& rumor =
                                    rumors.entries()[misc_random.next() % rumors.entries().size()];
                                talk_answer += (talk_answer.empty() ? "" : "  ") +
                                               data::cp1252_to_utf8(rumor.text);
                            }
                        } else {
                            talk_answer = say(20 + which * 2);
                            if (talk_answer.empty()) {
                                talk_answer = "They are unmoved.";
                            }
                        }
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_H &&
                       talking_to >= 0 && open_shop >= 0) {
                // Hire whoever is being talked to, at their row's weekly
                // cost — or let a follower go. Two seats, the panel's own.
                const auto here = people_of(*shops_here[static_cast<std::size_t>(open_shop)]);
                if (talking_to < static_cast<int>(here.size())) {
                    const auto person = here[static_cast<std::size_t>(talking_to)];
                    const auto hired =
                        std::find_if(hirelings.begin(), hirelings.end(),
                                     [&](const auto& h) { return h.npc_id == person.npc_id; });
                    const auto* row = professions.at(person.profession_id);
                    if (hired != hirelings.end()) {
                        talk_answer = hired->name + " leaves the party.";
                        hirelings.erase(hired);
                    } else if (!person.can_join || row == nullptr) {
                        talk_answer = "They cannot join the party.";
                    } else if (hirelings.size() >= game::kHirelingLimit) {
                        talk_answer = "The party has followers enough.";
                    } else if (gold < row->hire_cost) {
                        talk_answer =
                            "Their price is " + std::to_string(row->hire_cost) + " gold a week.";
                    } else {
                        gold -= row->hire_cost;
                        if (hirelings.empty()) {
                            next_wage_day = clock.day() + 7;
                        }
                        game::Hireling hire;
                        hire.npc_id = person.npc_id;
                        hire.name = person.name;
                        hire.profession_id = person.profession_id;
                        hire.profession = data::cp1252_to_utf8(row->name);
                        hire.weekly_cost = row->hire_cost;
                        hire.benefit = game::parse_benefit(row->party_benefit);
                        hirelings.push_back(std::move(hire));
                        talk_answer = row->join_text.empty() ? person.name + " joins the party."
                                                             : data::cp1252_to_utf8(row->join_text);
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_B &&
                       shown_member < 0 && shown_pack < 0 && open_shop < 0 &&
                       startup.world_active() && !show_journal) {
                // Open the book of the first member with anything in it.
                for (std::size_t i = 0; i < party.size(); ++i) {
                    if (!party[i].known_spells.empty()) {
                        book_member = static_cast<int>(i);
                        book_school = 0;
                        book_pick = 0;
                        break;
                    }
                }
                if (book_member < 0) {
                    pick_up_message = "Open a pack (I) and use a spellbook (U)";
                    pick_up_shown = frame_ms;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN &&
                       (event.key.key == SDLK_H ||
                        (event.key.key == SDLK_S && active == Panel::World && !event.key.repeat)) &&
                       shown_member < 0 && shown_pack < 0 && open_shop < 0) {
                // Cast what somebody knows, at the table's cost and the
                // prose's numbers: the best heal they can afford when anyone
                // is wounded, else the best damage at what the party aims
                // at. Books taught the knowledge; which spell "best" means —
                // the largest parsed amount — is this engine's. `inferred`
                bool cast = false;
                bool wounded = false;
                std::size_t worst = 0;
                int missing = 0;
                for (std::size_t i = 0; i < party.size(); ++i) {
                    const int gap = party[i].max_hit_points - party[i].hit_points;
                    if (party[i].hit_points > 0 && gap > missing) {
                        missing = gap;
                        worst = i;
                        wounded = true;
                    }
                }
                // A spell reaches the missile band, the same range the
                // monsters' own shots use.
                const std::size_t target =
                    game::aimed_actor(session, battle, camera.position,
                                      click_ray.value_or(camera.forward()), game::kMissileRange);
                // A readied spell outranks the heuristic: the first member
                // holding one casts exactly it, the player's own choice.
                for (std::size_t i = 0; i < party.size() && !cast; ++i) {
                    const int id = readied[i] != 0 ? readied[i] : quick[i];
                    auto& caster = party[i];
                    const auto* spell =
                        id > 0 ? spell_stats.at(static_cast<std::size_t>(id)) : nullptr;
                    if (spell == nullptr || !caster.can_act()) {
                        continue;
                    }
                    const int points = spell_skill_of(caster, *spell);
                    // The points above already exclude the mastery bits.
                    const auto school =
                        caster.skills.find(std::string(game::school_skill(spell->school)));
                    const int rank =
                        school == caster.skills.end() ? 0 : game::rank_of(school->second);
                    const int cost = rank >= 2   ? spell->cost_master
                                     : rank == 1 ? spell->cost_expert
                                                 : spell->cost_normal;
                    if (caster.spell_points < cost) {
                        pick_up_message = caster.name + " lacks the spell points for " +
                                          data::cp1252_to_utf8(spell->name);
                        pick_up_shown = frame_ms;
                        cast = true;
                        break;
                    }
                    // The executable keeps its own list of which spells are
                    // thrown at the world; one of those with nothing in
                    // reach is not cast at all, and costs nothing.
                    if (game::spell_is_aimed(spell->id) && target == game::kNoActor) {
                        pick_up_message = "Nothing in reach to cast at";
                        pick_up_shown = frame_ms;
                        cast = true;
                        break;
                    }
                    const data::SpellEffect effect = data::parse_spell_effect(*spell, rank);
                    if (live.apply_sight_spell(spell->id, points, rank)) {
                        caster.spell_points -= cost;
                        ambient.play_spell(spell->id);
                        pick_up_message =
                            caster.name + " casts " + data::cp1252_to_utf8(spell->name);
                    } else if (!effect.heal.empty() ||
                               game::traced_heal(spell->id, points, rank) > 0) {
                        caster.spell_points -= cost;
                        ambient.play_spell(spell->id);
                        const std::string mended =
                            pour_heal(spell->id, heal_amount(*spell, effect, points, rank), worst);
                        pick_up_message = caster.name + " casts " +
                                          data::cp1252_to_utf8(spell->name) + " on " + mended;
                    } else if (!effect.damage.empty() || !effect.damage_per_skill.empty()) {
                        if (target == game::kNoActor) {
                            pick_up_message = "Nothing in reach to cast at";
                            pick_up_shown = frame_ms;
                            cast = true;
                            break;
                        }
                        caster.spell_points -= cost;
                        ambient.play_spell(spell->id);
                        SpellShot shot;
                        shot.target = target;
                        shot.flat = effect.damage;
                        shot.per_skill = effect.damage_per_skill;
                        // The executable's own dice, where the spell has a case;
                        // the prose stands where it has none.
                        if (data::SpellRange f, p;
                            game::traced_damage_ranges(spell->id, points, f, p)) {
                            shot.flat = f;
                            shot.per_skill = p;
                        }
                        shot.skill = points;
                        shot.element = spell->element;
                        shot.reach = effect.reach;
                        shot.caster = caster.name;
                        shot.flight.animation =
                            game::spell_sprite_group(spell->school, spell->number);
                        const std::string burst =
                            game::spell_sprite_group(spell->school, spell->number, true);
                        if (!session.sprite_frames.group(burst).empty()) {
                            shot.burst = burst;
                        }
                        shot.flight.position = camera.position;
                        shot.flight.target = session.actors[target].position;
                        shot.flight.target.y += 32.0f;
                        pick_up_message =
                            caster.name + " casts " + data::cp1252_to_utf8(spell->name);
                        spell_shots.push_back(std::move(shot));
                    } else if (std::string lifted = cure_with(*spell, points); !lifted.empty()) {
                        caster.spell_points -= cost;
                        ambient.play_spell(spell->id);
                        pick_up_message = caster.name + " casts: " + lifted;
                    } else {
                        pick_up_message =
                            data::cp1252_to_utf8(spell->name) + " has nothing to do here";
                    }
                    pick_up_shown = frame_ms;
                    cast = true;
                }
                if (event.key.key == SDLK_S && !cast) {
                    pick_up_message = "No readied spell available";
                    pick_up_shown = frame_ms;
                    continue;
                }
                for (auto& caster : party) {
                    if (!caster.can_act() || cast) {
                        continue;
                    }
                    // First, whatever somebody suffers that this caster can
                    // lift: the cures outrank the heals, the way the heals
                    // outrank the smiting.
                    for (const int id : caster.known_spells) {
                        const auto* spell = spell_stats.at(static_cast<std::size_t>(id));
                        if (spell == nullptr || caster.spell_points < spell->cost_normal) {
                            continue;
                        }
                        if (std::string lifted = cure_with(*spell, spell_skill_of(caster, *spell));
                            !lifted.empty()) {
                            caster.spell_points -= spell->cost_normal;
                            ambient.play_spell(id);
                            pick_up_message = caster.name + " casts: " + lifted;
                            pick_up_shown = frame_ms;
                            cast = true;
                            break;
                        }
                    }
                    if (cast) {
                        break;
                    }
                    const data::SpellStatsEntry* best = nullptr;
                    data::SpellEffect best_effect;
                    int best_amount = 0;
                    for (const int id : caster.known_spells) {
                        const auto* spell = spell_stats.at(static_cast<std::size_t>(id));
                        if (spell == nullptr || caster.spell_points < spell->cost_normal) {
                            continue;
                        }
                        const int points = spell_skill_of(caster, *spell);
                        const data::SpellEffect effect =
                            data::parse_spell_effect(*spell, game::rank_of(points));
                        const int amount =
                            wounded ? effect.heal.high
                                    : effect.damage.high + effect.damage_per_skill.high * points;
                        if (amount > best_amount &&
                            (wounded
                                 ? !effect.heal.empty()
                                 : !effect.damage.empty() || !effect.damage_per_skill.empty())) {
                            best = spell;
                            best_effect = effect;
                            best_amount = amount;
                        }
                    }
                    if (best == nullptr) {
                        continue;
                    }
                    if (wounded) {
                        caster.spell_points -= best->cost_normal;
                        ambient.play_spell(best->id);
                        const int held = spell_skill_of(caster, *best);
                        const std::string mended = pour_heal(
                            best->id, heal_amount(*best, best_effect, held, game::rank_of(held)),
                            worst);
                        pick_up_message = caster.name + " casts " +
                                          data::cp1252_to_utf8(best->name) + " on " + mended;
                    } else if (target != game::kNoActor) {
                        caster.spell_points -= best->cost_normal;
                        ambient.play_spell(best->id);
                        // The bolt carries the blow; it lands on arrival.
                        SpellShot shot;
                        shot.target = target;
                        shot.flat = best_effect.damage;
                        shot.per_skill = best_effect.damage_per_skill;
                        if (data::SpellRange f, p; game::traced_damage_ranges(
                                best->id, spell_skill_of(caster, *best), f, p)) {
                            shot.flat = f;
                            shot.per_skill = p;
                        }
                        shot.skill = spell_skill_of(caster, *best);
                        shot.element = best->element;
                        shot.reach = best_effect.reach;
                        shot.caster = caster.name;
                        // A school with no projectile group flies unseen
                        // rather than borrowing another school's art.
                        shot.flight.animation =
                            game::spell_sprite_group(best->school, best->number);
                        const std::string burst =
                            game::spell_sprite_group(best->school, best->number, true);
                        if (!session.sprite_frames.group(burst).empty()) {
                            shot.burst = burst;
                        }
                        shot.flight.position = camera.position;
                        shot.flight.target = session.actors[target].position;
                        shot.flight.target.y += 32.0f;
                        pick_up_message =
                            caster.name + " casts " + data::cp1252_to_utf8(best->name);
                        spell_shots.push_back(std::move(shot));
                    } else {
                        pick_up_message = "Nothing in reach to cast at";
                    }
                    pick_up_shown = frame_ms;
                    cast = true;
                }
                pending_round = pending_round || (turn_based && cast);
                if (!cast) {
                    pick_up_message = "Nobody can cast what the moment needs";
                    pick_up_shown = frame_ms;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_SPACE &&
                       active == Panel::World && (!turn_based || !event.key.repeat)) {
                if (const auto take =
                        game::pointed_item(session, camera.position, camera.forward())) {
                    pick_up_message =
                        game::take_nearby(session, item_stats, cache, camera.position, packs, take);
                    if (pick_up_message.empty())
                        pick_up_message = "No room in the packs";
                    pick_up_shown = frame_ms;
                } else
                    want_strike = true;
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_P &&
                       shown_member < 0 && shown_pack < 0 && open_shop < 0) {
                // The Gate Master "casts the Town Portal spell at master
                // ranking once per day" — and master rank "gives choice of
                // destination", so the list opens.
                const bool gated = std::any_of(hirelings.begin(), hirelings.end(),
                                               [](const auto& h) { return h.benefit.town_portal; });
                if (!gated) {
                    pick_up_message = "Nobody here can open a portal";
                } else if (portal_used_day == clock.day()) {
                    pick_up_message = "The Gate Master has already cast today";
                } else if (visited_towns.empty()) {
                    pick_up_message = "The portal finds no town to open on";
                } else {
                    porting = !porting;
                    pick_up_message.clear();
                }
                pick_up_shown = frame_ms;
            } else if (event.type == SDL_EVENT_KEY_DOWN && beaconing && event.key.key >= SDLK_1 &&
                       event.key.key <= SDLK_9) {
                const auto pick = static_cast<std::size_t>(event.key.key - SDLK_1);
                if (pick < beacons.size()) {
                    // Recall to a standing marker, which burns it.
                    const auto chosen = beacons[pick];
                    beacons.erase(beacons.begin() + static_cast<std::ptrdiff_t>(pick));
                    beaconing = false;
                    ambient.play_spell(33);
                    pick_up_message = "The beacon calls the party back";
                    pick_up_shown = frame_ms;
                    if (session.file_name == chosen.map || open_map(chosen.map)) {
                        camera.position = chosen.at;
                    }
                } else if (pick == beacons.size() &&
                           static_cast<int>(beacons.size()) < beacon_capacity) {
                    beacons.push_back(
                        {session.file_name, camera.position, clock.minutes() + beacon_decay});
                    beaconing = false;
                    pick_up_message = "A beacon marks this spot";
                    pick_up_shown = frame_ms;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && porting && event.key.key >= SDLK_1 &&
                       event.key.key <= SDLK_9) {
                const auto pick = static_cast<std::size_t>(event.key.key - SDLK_1);
                if (pick < visited_towns.size()) {
                    porting = false;
                    portal_used_day = clock.day();
                    const std::string town = visited_towns[pick];
                    ambient.play_spell(31);
                    pick_up_message = "The portal opens";
                    pick_up_shown = frame_ms;
                    if (open_map(town)) {
                        live.arrive_at_start();
                        camera.yaw = 0.6f;
                        camera.pitch = -0.3f;
                    }
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && shown_pack >= 0 &&
                       (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT ||
                        event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) {
                pack_cursor_x += event.key.key == SDLK_RIGHT  ? 1
                                 : event.key.key == SDLK_LEFT ? -1
                                                              : 0;
                pack_cursor_y += event.key.key == SDLK_DOWN ? 1 : event.key.key == SDLK_UP ? -1 : 0;
                pack_cursor_x = std::clamp(pack_cursor_x, 0, game::kPackWidth - 1);
                pack_cursor_y = std::clamp(pack_cursor_y, 0, game::kPackHeight - 1);
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_R &&
                       shown_member < 0 && shown_pack < 0 && open_shop < 0) {
                rest_screen = true;
            } else if (rest_screen && (event.type == SDL_EVENT_KEY_DOWN ||
                                       event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)) {
                // The camp's own buttons: rest and heal, sleep to dawn, or
                // sit an hour out; the exit plate folds the blanket.
                int chosen = -1;
                if (event.type == SDL_EVENT_KEY_DOWN) {
                    const auto key = event.key.key;
                    chosen = key >= SDLK_1 && key <= SDLK_3 ? static_cast<int>(key - SDLK_1)
                             : key == SDLK_ESCAPE           ? 3
                                                            : -1;
                } else if (event.button.button == SDL_BUTTON_LEFT) {
                    const int mx = static_cast<int>(event.button.x);
                    const int my = static_cast<int>(event.button.y);
                    if (mx >= 65 && mx < 219) {
                        if (my >= 241 && my < 268) {
                            chosen = 0;
                        } else if (my >= 271 && my < 298) {
                            chosen = 1;
                        } else if (my >= 301 && my < 328) {
                            chosen = 2;
                        }
                    }
                    if (mx >= 285 && mx < 439 && my >= 308 && my < 345) {
                        chosen = 3;
                    }
                }
                if (chosen >= 0) {
                    ambient.play_once("ClickIn");
                }
                if (chosen == 0 || chosen == 1) {
                    speak(party[0], 21);  // line 21: the goodnight
                }
                if (chosen == 0) {
                    want_rest = true;
                    rest_screen = false;
                } else if (chosen == 1) {
                    // Sleep so the eight hours of rest end at five in the
                    // morning: wait out the difference first.
                    const int now_minute = static_cast<int>(clock.minutes() % game::kMinutesPerDay);
                    const int dawn = 5 * game::kMinutesPerHour;
                    const int wait =
                        ((dawn - now_minute - 8 * game::kMinutesPerHour) % game::kMinutesPerDay +
                         game::kMinutesPerDay) %
                        game::kMinutesPerDay;
                    clock.advance_minutes(wait);
                    want_rest = true;
                    rest_screen = false;
                } else if (chosen == 2) {
                    clock.advance_hours(1);
                    pick_up_message = "An hour passes at the fire";
                    pick_up_shown = frame_ms;
                } else if (chosen == 3) {
                    rest_screen = false;
                }
            } else if (event.type == SDL_EVENT_MOUSE_MOTION && startup.world_active() &&
                       mouse_look && !cursor_free && active == Panel::World) {
                camera.yaw -= event.motion.xrel * game::kMouseSensitivity;
                camera.pitch -= event.motion.yrel * game::kMouseSensitivity;
            }
        }

        const bool navigating = panel() == Panel::World;
        const bool relative = navigating && !cursor_free;
        if (mouse_look && SDL_GetWindowRelativeMouseMode(window) != relative)
            SDL_SetWindowRelativeMouseMode(window, relative);
        const auto* keys = SDL_GetKeyboardState(nullptr);
        game::MoveInput in;
        const bool moving = navigating && !turn_based;
        const bool sidestep = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
        in.forward = moving && (smoke_walking || keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]);
        in.back = moving && (keys[SDL_SCANCODE_DOWN] || (!cursor_free && keys[SDL_SCANCODE_S]));
        in.left = moving &&
                  ((sidestep && keys[SDL_SCANCODE_LEFT]) || (!cursor_free && keys[SDL_SCANCODE_A]));
        in.right = moving && ((sidestep && keys[SDL_SCANCODE_RIGHT]) ||
                              (!cursor_free && keys[SDL_SCANCODE_D]));
        in.down = moving && (keys[SDL_SCANCODE_INSERT] || (!cursor_free && keys[SDL_SCANCODE_Q]));
        in.up = moving && (keys[SDL_SCANCODE_DELETE] || (!cursor_free && keys[SDL_SCANCODE_E]));
        const bool message_paused = script_message.active() || queued_script.has_value() ||
                                    !overland.empty() || show_victory || open_shop >= 0;
        // The player cannot defend the party while a panel owns the controls.
        // FixedSteps discards the paused interval when the world regains focus.
        const int steps =
            simulation_steps.advance(game::FixedSteps::Clock::now(), navigating && !message_paused,
                                     smoke_mode != 0 || !screenshot.empty());
        in.dt = game::FixedSteps::kStep;
        // AlwaysRun from the install's own ini: shift walks instead.
        const bool shifted = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
        const bool running_now = ini_always_run ? !shifted : shifted;
        in.speed = running_now ? 1200.0f : 400.0f;

        // Footfalls: the ground's own Walk/Run sound at a walking cadence
        // while the party moves in the world. The cadence is the engine's.
        if (startup.world_active() && !message_paused && open_shop < 0 && shown_member < 0 &&
            shown_pack < 0 && book_member < 0 && !rest_screen && mouse_look &&
            (in.forward || in.back || in.left || in.right)) {
            step_timer -= static_cast<float>(steps) * in.dt;
            if (step_timer <= 0.0f) {
                const bool running = running_now;
                ambient.play_step(
                    std::string(running ? "Run" : "Walk") +
                    std::string(session.ground_at(camera.position.x, camera.position.z)));
                step_timer = running ? 0.34f : 0.52f;
            }
        } else {
            step_timer = 0.0f;
        }

        float animation_dt = 0;
        for (int tick = 0; tick < steps; ++tick) {
            if (navigating && !sidestep && keys[SDL_SCANCODE_LEFT] && shown_pack < 0)
                camera.yaw += game::kLookSpeed * in.dt;
            if (navigating && !sidestep && keys[SDL_SCANCODE_RIGHT] && shown_pack < 0)
                camera.yaw -= game::kLookSpeed * in.dt;
            if (startup.world_active() && shown_pack < 0 && open_shop < 0 &&
                !script_message.active()) {
                game::nudge_weather(weather_drift, keys[SDL_SCANCODE_LEFT],
                                    keys[SDL_SCANCODE_RIGHT], script_state.world_gate);
            }
            if (navigating && keys[SDL_SCANCODE_PAGEUP])
                camera.pitch += game::kLookSpeed * in.dt;
            if (navigating && keys[SDL_SCANCODE_PAGEDOWN])
                camera.pitch -= game::kLookSpeed * in.dt;
            camera.pitch =
                std::clamp(camera.pitch, -render::Camera::kMaxPitch, render::Camera::kMaxPitch);

            const auto update = live.advance(in, fly, monster_stats, spell_stats);
            const float sim_dt = update.elapsed;
            animation_dt += sim_dt;
            if (!update.message.empty()) {
                pick_up_message = update.message;
                pick_up_shown = frame_ms;
            }
            for (const auto id : update.sounds) {
                if (const auto* sound = session.sounds.find(id))
                    ambient.play_once(sound->name);
            }
            if (sim_dt <= 0)
                continue;
            for (auto& burst : spell_bursts)
                burst.age += sim_dt;
            for (auto& shot : spell_shots) {
                shot.age += sim_dt;
                shot.flight.animation_ticks =
                    static_cast<std::uint32_t>(shot.age * game::kSpriteTicksPerSecond);
                // The bolt tracks its monster the way the fight does; on
                // arrival the blow lands with the spell's own numbers.
                if (shot.target < session.actors.size() && battle.alive(shot.target)) {
                    shot.flight.target = session.actors[shot.target].position;
                    shot.flight.target.y += 32.0f;
                }
                if (!game::advance_launch(shot.flight, sim_dt)) {
                    continue;
                }
                if (!shot.burst.empty()) {
                    spell_bursts.push_back({shot.burst, shot.flight.target, 0});
                }
                if (std::string blow = battle.smite_area(
                        shot.target, shot.flat, shot.per_skill, shot.skill, shot.element,
                        shot.caster, shot.reach, session, monster_stats, item_stats, random_items,
                        standard_bonuses, special_bonuses);
                    !blow.empty()) {
                    pick_up_message = std::move(blow);
                    pick_up_shown = frame_ms;
                }
            }
            std::erase_if(spell_shots, [](const SpellShot& s) { return s.flight.arrived; });
            std::erase_if(spell_bursts,
                          [](const SpellBurst& b) { return b.age >= kImpactSeconds; });
        }
        game::AimedFace aimed{};
        std::optional<game::DecorationInteraction> aimed_decoration;
        if (startup.world_active() && menu.page == MenuPage::Closed && !show_victory &&
            overland.empty()) {
            live.tick_conditions();

            // Nobody left standing: the party loses. Somebody drags the four
            // back to the last town — a week gone, the name dented, everyone
            // waking at a single hit point — every number the engine's own,
            // marked; the tables say nothing about defeat.
            {
                if (!message_paused && live.recover_from_defeat()) {
                    pick_up_message = "The party is dragged from the field. A week is lost.";
                    pick_up_shown = frame_ms;
                    const auto refuge = live.defeat_destination();
                    if (game::map_memory_key(refuge) != game::map_memory_key(session.file_name) &&
                        !open_map(refuge)) {
                        pick_up_message =
                            "The road is closed. You recover at the local starting point.";
                    }
                    live.arrive_at_refuge();
                    want_strike = false;
                    spell_shots.clear();
                    spell_bursts.clear();
                }
            }

            if (auto message = live.update_hirelings(); !message.empty()) {
                pick_up_message = std::move(message);
                pick_up_shown = frame_ms;
            }
            if (!message_paused && live.refill_if_due(monster_stats, cache)) {
                shown_animation.assign(session.actors.size(), {});
                poses.clear();
                pick_up_message = session.title() + " has filled with monsters again";
                pick_up_shown = frame_ms;
            }
            poses.resize(session.actors.size());
            shown_animation.resize(poses.size());
            for (std::size_t i = 0; i < poses.size(); ++i) {
                auto& pose = poses[i];
                const auto& actor = session.actors[i];
                if (pose.advance(battle.animation_of(i), actor.position, animation_dt, i)) {
                    auto& name = shown_animation[i];
                    name = game::actor_animation(session.monsters, session.sprite_frames, cache,
                                                 actor.monster_id, pose.kind);
                    const auto group =
                        session.sprite_frames.group(name.empty() ? actor.animation : name);
                    pose.duration = group.empty() ? 0 : group.front().group_length;
                }
            }

            // Armour class is what the party is wearing plus its own footwork.
            for (std::size_t i = 0; i < party.size(); ++i) {
                // The worn enchantments, recomputed fresh: the standard rows'
                // own stats at their rolled strengths, the specials' parsed
                // prose.
                party[i].gear_attributes.fill(0);
                std::array<int, game::kAttributeCount> slot_seen{};
                party[i].gear_resistances.fill(0);
                // The party's own protections stand on top of whatever the
                // character carries: the five slots the stat getter reads, in
                // MONSTERS.TXT's own column order.
                for (std::size_t r = 0; r < data::kResistanceCount; ++r) {
                    party[i].gear_resistances[r] += party_buffs.resistance(r, clock.minutes());
                }
                int gear_armor = 0;
                for (std::size_t slot = 0; slot < game::kSlotCount; ++slot) {
                    if (party[i].equipped[slot] <= 0 || party[i].equipped_broken[slot]) {
                        continue;
                    }
                    const game::EnchantPower power =
                        power_of_enchant(party[i].worn_standard[slot], party[i].worn_strength[slot],
                                         party[i].worn_special[slot]);
                    for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
                        party[i].gear_attributes[a] += power.attributes[a];
                        // And the character's own buff slot for that attribute,
                        // if a spell has filled it.
                        if (const int slot = game::buff_slot_for_stat(static_cast<int>(a));
                            slot >= 0 && slot_seen[a] == 0) {
                            party[i].gear_attributes[a] += party[i].buffs.power(
                                static_cast<std::size_t>(slot), clock.minutes());
                            slot_seen[a] = 1;
                        }
                        // And what the executable's own walk over the special
                        // gives that stat, which the prose does not say.
                        party[i].gear_attributes[a] += game::special_stat_bonus(
                            party[i].worn_special[slot], static_cast<int>(a));
                    }
                    for (std::size_t r = 0; r < data::kResistanceCount; ++r) {
                        party[i].gear_resistances[r] += power.resistances[r];
                    }
                    gear_armor += power.armor_class;
                }
                // Worn skill on top of worn steel: each equipped piece whose
                // Skill Group's own line grants Armor Class adds the wearer's
                // points in it, the Squire's bonus included.
                int skilled_armor = 0;
                int squire = 0;
                for (const auto& h : hirelings) {
                    squire = std::max(squire, h.benefit.armor_skill_bonus);
                }
                for (std::size_t slot = 0; slot < game::kSlotCount; ++slot) {
                    const int worn = party[i].equipped[slot];
                    if (worn <= 0 || party[i].equipped_broken[slot]) {
                        continue;
                    }
                    const auto* row = item_stats.at(static_cast<std::size_t>(worn));
                    if (row == nullptr || row->skill_group.empty()) {
                        continue;
                    }
                    int points = squire;
                    if (const auto it = party[i].skills.find(row->skill_group);
                        it != party[i].skills.end()) {
                        points += game::skill_points(it->second);
                    }
                    skilled_armor += power_of_skill(row->skill_group, points).armor;
                }
                // "Increases the armor class of a character by 5 + 1 point per
                // point of skill in Earth Magic" — Stone Skin, out of slot 4.
                int warded = 0;
                if (const int stone =
                        party[i].buffs.power(game::CharacterBuff::StoneSkin, clock.minutes());
                    stone > 0) {
                    warded = game::kBlessBase + stone;
                }
                party[i].armor_class = game::traced_armor_class(
                    game::armour_of(party[i], item_stats) + party[i].temp_armor + skilled_armor +
                        gear_armor + warded,
                    party[i].armor_bonus,
                    game::attribute_bonus(party[i].attribute(game::Attribute::Speed)));
            }

            // An hour awake is an hour worn: the counter climbs, and past its
            // second hour it lays Weak on anyone not already afflicted.
            if (const std::int64_t hour_now = clock.minutes() / game::kMinutesPerHour;
                hour_now != fatigue_hour) {
                hours_awake += static_cast<int>(hour_now - fatigue_hour);
                fatigue_hour = hour_now;
                if (hours_awake >= game::kFatigueWeakAfterHours) {
                    for (auto& who : party) {
                        if (who.affliction.empty() && who.hit_points > 0) {
                            who.affliction = "Weak";
                            who.affliction_minute = clock.minutes();
                        }
                    }
                }
            }

            if (want_rest) {
                const auto result = live.camp();
                if (result == game::RestResult::Rested) {
                    speak(party[0], 22);  // line 22: the waking word
                }
                pick_up_message = game::rest_message(result, clock);
                pick_up_shown = frame_ms;
            }

            // Doors, signs and switches: using one walks its event, and the
            // event's own checks decide what happens — a gated exit stays shut
            // until the quest bit it asks for is set. See
            // docs/formats/map-events.md.
            const auto use_ray = click_ray.value_or(want_strike ? camera.forward() : pointer_ray());
            aimed = game::aimed_face(session, camera.position, use_ray);
            aimed_decoration = game::aimed_decoration(session, camera.position, use_ray);
            if (aimed_decoration &&
                (!aimed.found() || aimed_decoration->distance < aimed.distance)) {
                aimed.event_id = aimed_decoration->event;
                aimed.distance = aimed_decoration->distance;
            } else {
                aimed_decoration.reset();
            }
            // `--walk N` uses event N as though the party had, once, on startup;
            // `--smoke-event N` does the same during the acceptance run.
            const bool exercise_event = smoke_mode == 1 && smoke_event >= 0 && smoke_play_at >= 0 &&
                                        smoke_frame - smoke_play_at == 192;
            if (walk_on_start >= 0 || exercise_event) {
                aimed_decoration.reset();
                aimed.event_id =
                    static_cast<std::uint16_t>(walk_on_start >= 0 ? walk_on_start : smoke_event);
                aimed.distance = 0.0f;
                want_strike = true;
                walk_on_start = -1;
            }
            if (auto resumed = script_message.take_resume(session.file_name)) {
                queued_script = std::move(resumed);
            }
            if (queued_script &&
                game::script_scope(queued_script->map) != game::script_scope(session.file_name)) {
                queued_script.reset();
            }
            if (queued_script ||
                (!script_message.active() && want_strike && !attack_only && aimed.found())) {
                game::ScriptContinuation request;
                if (queued_script) {
                    request = *queued_script;
                } else {
                    request.map = session.file_name;
                    request.event = aimed.event_id;
                    request.global = aimed_decoration ? aimed_decoration->global
                                                      : !session.script.defines(aimed.event_id);
                    if (aimed_decoration && aimed_decoration->global)
                        request.decoration = aimed_decoration->index;
                }
                queued_script.reset();
                const bool local = !request.global;
                const int food_before = party_food;
                const bool already_won = live.won();
                const auto outcome = live.interact(global_script, request, shown_member, item_stats,
                                                   &script_item_generator);
                if (!already_won && live.won())
                    show_victory = true;
                if (exercise_event && request.event == smoke_event)
                    smoke_event_ran = outcome.ran;
                report_script_gaps(outcome, local ? session.file_name : "GLOBAL.EVT",
                                   request.event);
                for (const auto& spawn : outcome.object_spawns) {
                    const auto result = script_object_effects.spawn(spawn.request, session,
                                                                    item_stats, script_loot);
                    if (result.error != game::LootSpawnError::None || result.dropped != 0) {
                        std::cerr << "warning: object spawn in "
                                  << (local ? session.file_name : "GLOBAL.EVT") << " event "
                                  << request.event << " step " << static_cast<int>(spawn.sequence)
                                  << " object " << spawn.request.object_id << " error "
                                  << game::loot_spawn_error_name(result.error) << " dropped "
                                  << result.dropped << '\n';
                    }
                }
                apply_decorations(outcome);
                const std::string rewards =
                    reward_note(outcome, request.actor->member, food_before);

                // What it said, resolved before any travel drops these strings.
                // The map's own events speak through its `.STR`; the global
                // script's speak through `npctext.txt` — the letter quest's two
                // branches say exactly rows 1 and 3 of it.
                std::string said_text;
                for (const int index : outcome.said) {
                    std::string text;
                    if (local) {
                        if (index >= 0 &&
                            static_cast<std::size_t>(index) < session.script_strings.size()) {
                            text = data::cp1252_to_utf8(std::string(
                                session.script_strings.at(static_cast<std::size_t>(index))));
                        }
                    } else if (const auto* entry = dialogue.at(index); entry != nullptr) {
                        text = data::cp1252_to_utf8(entry->text);
                    }
                    if (!text.empty()) {
                        said_text += (said_text.empty() ? "" : "  ") + text;
                    }
                }

                if (outcome.message) {
                    std::string text;
                    const int index = outcome.message->text;
                    if (local && index >= 0 &&
                        static_cast<std::size_t>(index) < session.script_strings.size()) {
                        text = data::cp1252_to_utf8(
                            session.script_strings.at(static_cast<std::size_t>(index)));
                    } else if (!local) {
                        if (const auto* entry = dialogue.at(index)) {
                            text = data::cp1252_to_utf8(entry->text);
                        }
                    }
                    auto continuation = request;
                    continuation.sequence = outcome.message->resume_at;
                    script_message.show(std::move(continuation), std::move(text));
                    want_strike = false;
                    pending_round = false;
                }

                if (!outcome.failed_items.empty()) {
                    said_text += (said_text.empty() ? "" : "  ") +
                                 std::string("An item reward could not be created.");
                }

                (void)game::apply_script_faces(session, outcome.faces, face_changes);
                (void)game::apply_script_pictures(session, outcome.pictures, picture_changes);

                const bool doors_moved = live.apply_doors(outcome);
                // A summon fills the room: the count it asks, from the map's
                // own encounter slot, in the A/B/C variant it names, spread
                // around the point the way spawn groups are.
                bool summoned = false;
                for (const auto& called : outcome.summons) {
                    if (called.slot < 1 || called.slot > 3) {
                        continue;
                    }
                    const auto& slot_data =
                        session.encounters[static_cast<std::size_t>(called.slot - 1)];
                    const int base = world::encounter_monster_id(monster_stats, slot_data);
                    if (base <= 0) {
                        continue;
                    }
                    const int monster_id = base + std::clamp(called.variant, 1, 3) - 1;
                    for (int i = 0; i < std::max(1, called.count); ++i) {
                        const auto [dx, dy] = world::spawn_offset(i, std::max(1, called.count));
                        const render::Vec3 at =
                            world::to_render_space(called.x + static_cast<int>(dx),
                                                   called.y + static_cast<int>(dy), called.z);
                        summoned =
                            world::summon_actor(monster_stats, cache, monster_id, at, session) ||
                            summoned;
                    }
                }
                if (summoned) {
                    battle.recruit(session, monster_stats);
                    mob.recruit(session, monster_stats);
                    shown_kind.resize(session.actors.size(), world::MonsterAnimation::Stand);
                    shown_animation.resize(session.actors.size());
                }
                // A launch puts its sprite in the air; an aimless one flies at
                // the party, which is this engine's reading of a trap.
                if (!outcome.launches.empty()) {
                    auto started = game::start_launches(outcome.launches, session.sprite_frames,
                                                        camera.position);
                    launches.insert(launches.end(), started.begin(), started.end());
                }
                for (const auto& sound : outcome.sounds) {
                    if (const auto* row = session.sounds.find(sound.id)) {
                        ambient.play_once(row->name);
                    }
                }
                for (const auto& binding : outcome.quick_spells) {
                    if (binding.member < 0 ||
                        static_cast<std::size_t>(binding.member) >= quick.size()) {
                        continue;
                    }
                    const auto member = static_cast<std::size_t>(binding.member);
                    quick[member] = binding.spell;
                    party[member].quick_spell = binding.spell;
                }
                if (outcome.dialogue_reset) {
                    talk_answer.clear();
                    approaches_used.clear();
                }
                if (outcome.speak_npc && *outcome.speak_npc > 0) {
                    const int npc = *outcome.speak_npc;
                    bool found = false;
                    for (std::size_t shop = 0; shop < shops_here.size() && !found; ++shop) {
                        const auto here = people_of(*shops_here[shop]);
                        for (std::size_t person = 0; person < here.size(); ++person) {
                            if (here[person].npc_id != npc) {
                                continue;
                            }
                            open_shop = static_cast<int>(shop);
                            talking_to = static_cast<int>(person);
                            shop_stock = stock_for(
                                *shops_here[shop],
                                static_cast<std::uint32_t>(shops_here[shop]->id) * 2654435761U);
                            shop_said.clear();
                            found = true;
                            break;
                        }
                    }
                }
                // A question stops the walk and waits at the message line.
                if (outcome.ask && local) {
                    ask_event = request.event;
                    ask_pending = *outcome.ask;
                    ask_context = request;
                    ask_typed.clear();
                }

                if (doors_moved) {
                    // No script opcode names event sounds — a sweep of every
                    // unnamed opcode's arguments against the sound table found
                    // none — so the working of a door is this engine's choice
                    // from the archive's own names. `inferred` The geometry
                    // itself follows over the next frames, at the door's speed.
                    ambient.play_once("stone door0101");
                } else if (!outcome.retextures.empty()) {
                    ambient.play_once("WoodDRClose");
                }

                // A door into an establishment opens its counter.
                if (outcome.building != 0) {
                    if (outcome.building == 601) {
                        said_text = "The sequence needs containment. Return with the Ritual.";
                    }
                    for (std::size_t i = 0; i < shops_here.size(); ++i) {
                        if (static_cast<std::uint32_t>(shops_here[i]->id) != outcome.building) {
                            continue;
                        }
                        if (!clock.open(shops_here[i]->opens, shops_here[i]->closes)) {
                            pick_up_message = data::cp1252_to_utf8(shops_here[i]->name) +
                                              " is closed; open " +
                                              std::to_string(shops_here[i]->opens) + " to " +
                                              std::to_string(shops_here[i]->closes);
                            pick_up_shown = frame_ms;
                            break;
                        }
                        open_shop = static_cast<int>(i);
                        talking_to = -1;
                        shop_stock = stock_for(*shops_here[static_cast<std::size_t>(open_shop)],
                                               outcome.building * 2654435761U);
                        shop_said.clear();
                        if (const int visited = live.survey_stable(shops_here[i]->id); visited > 0)
                            shop_said =
                                "Prices recorded at " + std::to_string(visited) + " of 9 stables";
                        break;
                    }
                }
                // A chest gives up what the map's treasure level rolls — after
                // any trap its own record armed has its say. The check is the
                // original's, traced: the chest's trapped bit against the
                // acting character's Disarm and the map's lock number
                // (docs/formats/event-tables.md, "The chest flags word").
                if (outcome.chest >= 0 && !opened_chests.contains(outcome.chest)) {
                    auto trap = live.resolve_trap(outcome.chest);
                    for (std::size_t i = 0; i < party.size(); ++i) {
                        if (trap.dodged[i]) {
                            speak(party[i], 33);
                        }
                    }
                    std::string took = std::move(trap.message);
                    // The chest's own slots: the designers' fixed items and the
                    // −1..−6 placeholders the generator resolves against the
                    // map's treasure class.
                    const auto first = script_item_state.pending.size();
                    (void)live.claim_chest(outcome.chest, random_items, item_stats,
                                           standard_bonuses, special_bonuses);
                    for (std::size_t i = first; i < script_item_state.pending.size(); ++i) {
                        auto& item = script_item_state.pending[i];
                        const auto& row = *item_stats.at(static_cast<std::size_t>(item.item_id));
                        item.identified = item.identified || arrives_identified(row);
                        took +=
                            (took.empty() || took.back() == ' ' ? "You find " : ", ") +
                            data::cp1252_to_utf8(item.identified || row.unidentified_name.empty()
                                                     ? row.name
                                                     : row.unidentified_name);
                    }
                    said_text = took.empty() ? "The chest is empty" : took;
                    // The chest's own face: its record's first word is the
                    // DCHEST row, and that table's art runs CHEST01..CHEST08.
                    const auto look =
                        static_cast<std::size_t>(outcome.chest) < session.chest_looks.size()
                            ? session.chest_looks[static_cast<std::size_t>(outcome.chest)]
                            : 0;
                    chest_art = look < 8 ? static_cast<int>(look) : 0;
                    chest_note = said_text;
                }

                // A fountain's blessing: the walker keeps the seven attributes'
                // temporary bonuses in variables 25..31 — Might named by the
                // fountain's own words, the rest by the prose join, which puts
                // Speed at 29 and Accuracy at 30, the reverse of the sheet's
                // order — and they lie on the whole party until a rest.
                // `inferred` for the party-wide reach and the until.
                static constexpr std::size_t kTempOrder[7] = {0, 1, 2, 3, 5, 4, 6};
                for (std::size_t a = 0; a < game::kAttributeCount; ++a) {
                    const int bonus = script_state.variables[25 + static_cast<int>(a)];
                    if (bonus <= 0) {
                        continue;
                    }
                    for (auto& member : party) {
                        member.temp_attributes[kTempOrder[a]] =
                            std::max(member.temp_attributes[kTempOrder[a]], bonus);
                    }
                }

                if (!rewards.empty()) {
                    said_text += (said_text.empty() ? "" : "  ") + rewards;
                }
                if (request.npc_dialogue && !said_text.empty()) {
                    talk_answer = said_text;
                }
                if (!said_text.empty()) {
                    pick_up_message = said_text;
                    pick_up_shown = frame_ms;
                }

                // Travel last: it replaces the session everything above read.
                if (outcome.travel) {
                    const auto& travel = *outcome.travel;
                    const bool stays = travel.destination.empty();
                    if (stays || open_map(travel.destination)) {
                        live.arrive_at(travel);
                        pick_up_message =
                            stays ? "You step through" : "You travel to " + session.title();
                        pick_up_shown = frame_ms;
                    }
                }
                if (outcome.acted()) {
                    want_strike = false;  // using a door is not swinging at it
                }
            }

            if (want_strike && !live.prepare_strike()) {
                if (turn_based) {
                    pick_up_message = "The party recovers for one turn";
                    pick_up_shown = frame_ms;
                }
            } else if (want_strike) {
                auto result = live.strike(monster_stats, item_stats, random_items, standard_bonuses,
                                          special_bonuses, skill_table, click_ray);
                if (result.member) {
                    const auto who = *result.member;
                    auto& blow = result.message;
                    if (blow.find(" and kills it") != std::string::npos) {
                        speak(party[who], 1);  // line 1: the victor's word
                    }
                    // The release and the blow: archive names picked by
                    // this engine, marked as such.
                    const int held_now =
                        party[who].equipped[static_cast<std::size_t>(game::Slot::Weapon)];
                    const auto* held_row =
                        held_now > 0 ? item_stats.at(static_cast<std::size_t>(held_now)) : nullptr;
                    // The blow in the weapon's own voice: the archive
                    // names hits by kind and weight — sword, axe, blunt,
                    // arrow, light to heavy — and the skill group picks
                    // among them. The join is the engine's. `inferred`
                    if (held_row != nullptr &&
                        held_row->equip_type == data::ItemEquipType::Missile) {
                        ambient.play_once("ArchShoot");
                    } else {
                        const std::string kind =
                            held_row != nullptr ? held_row->skill_group : std::string();
                        const char weight = "lmh"[(frame_ms / 97) % 3];
                        const char digit =
                            static_cast<char>('1' + static_cast<int>((frame_ms / 97) % 3));
                        std::string name;
                        if (kind == "Axe") {
                            name = std::string("hit with axe0") + digit + weight;
                        } else if (kind == "Mace" || kind == "Staff") {
                            name = std::string("hit with blunt weapon 0") + digit + weight;
                        } else {
                            name = std::string("hit with sword 0") + digit + weight;
                        }
                        ambient.play_once(name);
                    }
                    pick_up_message = std::move(blow);
                    pick_up_shown = frame_ms;
                } else if (!result.message.empty()) {
                    pick_up_message = std::move(result.message);
                    pick_up_shown = frame_ms;
                }
            }
            live.update_month();
            for (const int killed : battle.take_kills()) {
                live.credit_kill(killed);
                // What a death costs the party's standing: fifty, once per body,
                // as the death handler takes it. Prison waits at the bound.
                if (game::reputation_after_death(reputation)) {
                    game::PartyRecord standing_record{reputation, party_deaths, prison_terms};
                    game::serve_prison_term(standing_record, script_state.awards);
                    reputation = standing_record.reputation;
                    prison_terms = standing_record.prison_terms;
                    shop_said = "The watch has seen enough. A term is served.";
                }
            }
            {
                int xp_bonus = 0;
                for (const auto& h : hirelings) {
                    xp_bonus = std::max(xp_bonus, h.benefit.experience_percent);
                }
                battle.award(party, xp_bonus);
                // The experience is banked and no more: the executable raises
                // no level by itself, so it is the training hall that spends it.
            }
            // What the kills left: the gold goes to the purse, the items to
            // whichever pack has room, and one line names the lot.
            std::string found_text;
            if (int found = battle.take_gold(); found > 0) {
                int gold_bonus = 0;
                for (const auto& h : hirelings) {
                    gold_bonus = std::max(gold_bonus, h.benefit.gold_percent);
                }
                found += found * gold_bonus / 100;
                gold += found;
                found_text = std::to_string(found) + " gold";
            }
            for (auto rolled : battle.take_loot()) {
                if (const auto* row = item_stats.at(static_cast<std::size_t>(rolled.item_id))) {
                    rolled.identified = arrives_identified(*row);
                    script_item_state.pending.push_back(rolled);
                }
            }
            if (!found_text.empty()) {
                pick_up_message = "You find " + found_text;
                pick_up_shown = frame_ms;
            }
            if (const int cut = battle.take_stolen(); cut > 0) {
                gold = std::max(0, gold - cut);
            }

            if (!message_paused && !script_message.active()) {
                for (auto it = script_item_state.pending.begin();
                     it != script_item_state.pending.end();) {
                    const auto* row = item_stats.at(static_cast<std::size_t>(it->item_id));
                    if (row == nullptr) {
                        ++it;
                        continue;
                    }
                    const auto& icon = cache.icon(row->picture);
                    const int width = std::max(1, game::cells_across(icon.width()));
                    const int height = std::max(1, game::cells_across(icon.height()));
                    if (game::deliver_script_item(*it, width, height, packs)) {
                        std::string name =
                            row->unidentified_name.empty() ? row->name : row->unidentified_name;
                        if (it->identified) {
                            name = game::enchanted_name(
                                row->name,
                                standard_bonuses.at(static_cast<std::size_t>(it->standard_bonus)),
                                special_bonuses.at(static_cast<std::size_t>(it->special_bonus)));
                        }
                        pick_up_message = "You receive " + data::cp1252_to_utf8(name);
                        pick_up_shown = frame_ms;
                        it = script_item_state.pending.erase(it);
                    } else {
                        ++it;
                    }
                }
                const auto spawned_taken = game::take_script_loot(script_loot, session, item_stats,
                                                                  cache, camera.position, packs);
                if (!spawned_taken.empty()) {
                    if (const auto* item =
                            item_stats.at(static_cast<std::size_t>(spawned_taken.back()))) {
                        pick_up_message = data::cp1252_to_utf8(item->name);
                        pick_up_shown = frame_ms;
                    }
                }
            }
            live.update_month();
            if (auto reward = live.settle_rewards(); !reward.empty()) {
                pick_up_message = std::move(reward);
                pick_up_shown = frame_ms;
            }
        }
        if (!startup.world_active()) {
            if (running) {
                draw_front_end();
                present_frame();
                if (screenshot.empty() && smoke_mode == 0)
                    SDL_Delay(8);
            }
            continue;
        }

        // The sea shimmers: the water tiles' own blue rings rotated a
        // step every few ticks and re-baked. The cadence is the engine's.
        if (session.outdoor() && !session.water_tiles.empty()) {
            // Six blended samples per 180 ms palette step.
            const int phase = static_cast<int>(frame_ms / 30);
            if (phase != water_phase) {
                water_phase = phase;
                for (const auto& tile : session.water_tiles) {
                    image::Bitmap rebaked;
                    if (image::decode_bitmap_cycled(
                            tile.raw, tile.ramp_lo, tile.ramp_len, phase / 6, rebaked,
                            static_cast<std::uint8_t>((phase % 6) * 256 / 6)) ==
                        image::BitmapError::None) {
                        render::Texture texture;
                        if (render::Texture::create(rebaked.width, rebaked.height,
                                                    std::move(rebaked.rgba), texture)) {
                            (void)session.tiles.set(tile.index, std::move(texture), true);
                        }
                    }
                }
            }
        }
        // Outdoors, both the sun and the sky follow the clock.
        const render::Color sky = session.outdoor() ? game::sky_colour(clock) : indoor_sky;
        scene.begin(camera, sky, session.outdoor() ? kOutdoorLens : render::Lens{});
        controls.reset(panel());
        const auto ticks = game::sprite_ticks(frame_ms);
        const float indoor_glow = clock.minutes() < torch_until ? 1.45f : 1.0f;
        const float illumination = session.outdoor() ? game::light_level(clock) : indoor_glow;

        if (session.outdoor()) {
            // The day's sky, rolled the original's way when the day turns.
            if (clock.day() != sky_day) {
                sky_day = clock.day();
                static constexpr std::array<int, 9> kFair{1, 3, 6, 7, 8, 9, 12, 14, 15};
                static constexpr std::array<int, 7> kOther{2, 5, 10, 13, 16, 18, 19};
                // Rendering must never advance gameplay randomness.
                Mm6Random sky_random{0xA1C4E317u + static_cast<std::uint32_t>(sky_day)};
                const int pick = static_cast<int>(sky_random.next() % 100) < 20
                                     ? kOther[sky_random.next() % kOther.size()]
                                     : kFair[sky_random.next() % kFair.size()];
                char rolled_name[8];
                std::snprintf(rolled_name, sizeof(rolled_name), "sky%02d", pick);
                sky_today = rolled_name;
            }
            draw_outdoor(scene, session, cache, game::sun_direction(clock), illumination, ticks);
            draw_sky(scene, cache, session, illumination, sky_today);
        } else {
            draw_indoor(
                scene, session, cache, lamp, illumination, &indoor_light,
                [&](std::size_t index) {
                    // Coarse: reject the whole room at once. A face
                    // without a sector (or with no sector data) falls
                    // through to the per-face test below.
                    if (index < session.blv.face_sector.size()) {
                        const std::uint16_t sec = session.blv.face_sector[index];
                        if (sec != world::kBlvFaceNoSector && sec < sector_bounds.size() &&
                            sector_bounds[sec].radius > 0.0f) {
                            if (!scene.might_see(sector_bounds[sec].center,
                                                 sector_bounds[sec].radius)) {
                                return true;
                            }
                        }
                    }
                    // Fine: per-face bounding sphere.
                    return index < face_bounds.size() && face_bounds[index].radius > 0.0f &&
                           !scene.might_see(face_bounds[index].center, face_bounds[index].radius);
                },
                ticks);
        }
        std::vector<game::ActiveLaunch> in_flight = launches;
        for (auto& sprite : script_object_effects.sprites(session.sprite_frames)) {
            in_flight.push_back(std::move(sprite));
        }
        for (const auto& loot : script_loot.objects) {
            const auto* descriptor = session.object_descriptors.at(loot.descriptor);
            if (descriptor != nullptr &&
                descriptor->sprite_frame_index < session.sprite_frames.size()) {
                game::ActiveLaunch sprite;
                sprite.animation =
                    session.sprite_frames.frames()[descriptor->sprite_frame_index].group_name;
                sprite.position = loot.position;
                in_flight.push_back(std::move(sprite));
            }
        }
        for (const auto& shot : spell_shots) {
            in_flight.push_back(shot.flight);
        }
        for (const auto& burst : spell_bursts) {
            game::ActiveLaunch flash;
            flash.animation = burst.animation;
            const auto frames = session.sprite_frames.group(burst.animation);
            if (!frames.empty())
                flash.animation_ticks = impact_frame(burst.age, frames.front().group_length);
            flash.position = burst.position;
            in_flight.push_back(std::move(flash));
        }
        draw_billboards(scene, session, cache, ticks, mob, camera.position, shown_animation,
                        in_flight, &battle,
                        {illumination, session.indoor() ? &indoor_light : nullptr}, poses);
        if (session.outdoor())
            scene.haze(sky, 1800.0f, 18000.0f, 0.82f);
        for (const auto& particle : script_object_effects.trail_particles()) {
            if (particle.remaining != 0)
                (void)scene.draw_point(particle.position, particle.color);
        }
        if (show_boxes && session.outdoor()) {
            draw_boxes(scene, session);
        }

        if (show_labels) {
            draw_labels(scene, session, font, camera.position);
        }

        for (std::size_t i = 0; i < party.size(); ++i) {
            if (party[i].hit_points < known_hp[i]) {
                wince_until[i] = frame_ms + 500;
                // Crossing below half is worth a word; line 34 is the
                // engine's pick for the pained one.
                if (party[i].hit_points * 2 < party[i].max_hit_points &&
                    known_hp[i] * 2 >= party[i].max_hit_points) {
                    speak(party[i], 34);
                }
            }
            known_hp[i] = party[i].hit_points;
        }
        if (shown_member < 0 && shown_pack < 0 && open_shop < 0 && startup.world_active() &&
            !show_journal) {
            std::array<bool, 4> wincing{};
            for (std::size_t i = 0; i < party.size(); ++i) {
                wincing[i] = frame_ms < wince_until[i];
            }
            draw_frame(scene, cache);
            draw_party_strip(scene, cache, party, wincing);
            // The aimed monster's blood, in the game's own bar: MHP_BG
            // with its end caps across the viewport's top, the fill strip
            // green, yellow or red as the target falls. The thresholds
            // between the three strips are the engine's. `inferred`
            if (const std::size_t aimed_now = game::aimed_actor(session, battle, camera.position,
                                                                pointer_ray(), game::kMissileRange);
                aimed_now != game::kNoActor &&
                (!cursor_free || kWorldView.contains(pointer_x, pointer_y))) {
                const auto [hp, max_hp] = battle.health_of(aimed_now);
                if (max_hp > 0) {
                    const int left = kWorldView.center_x() - 100;
                    const int top = 12;
                    blit(scene.framebuffer(), cache.icon("MHP_BG"), left, top);
                    const float frac =
                        std::clamp(static_cast<float>(hp) / static_cast<float>(max_hp), 0.0f, 1.0f);
                    const char* strip = frac > 0.5f    ? "MHP_GRN"
                                        : frac > 0.25f ? "MHP_YEL"
                                                       : "MHP_RED";
                    const auto& fill = cache.icon(strip);
                    const int width = static_cast<int>(frac * 200.0f);
                    // The strip clipped to the blood left: rows copied by hand
                    // because blit has no width limit.
                    if (!fill.empty() && width > 0) {
                        auto fb = scene.framebuffer().color();
                        const auto src = fill.pixels();
                        for (int y = 0; y < static_cast<int>(fill.height()); ++y) {
                            for (int x = 0; x < width && x < static_cast<int>(fill.width()); ++x) {
                                const auto si = (static_cast<std::size_t>(y) * fill.width() +
                                                 static_cast<std::size_t>(x)) *
                                                4;
                                if (src[si + 3] == 0) {
                                    continue;
                                }
                                const auto di = (static_cast<std::size_t>(top + 2 + y) * kWidth +
                                                 static_cast<std::size_t>(left + x)) *
                                                4;
                                fb[di] = src[si];
                                fb[di + 1] = src[si + 1];
                                fb[di + 2] = src[si + 2];
                            }
                        }
                    }
                    blit(scene.framebuffer(), cache.icon("MHP_CAPL"), left - 5, top);
                    blit(scene.framebuffer(), cache.icon("MHP_CAPR"), left + 200, top);
                }
            }
            if (arena_rank < 0 && session.file_name == "zarena.blv" && !battle.anything_alive()) {
                game::draw_text(scene.framebuffer(), font, 24, 40,
                                "The Arena: 1 Page, 2 Squire, 3 Knight, 4 Lord",
                                render::Color{235, 225, 170, 255}, render::Color{0, 0, 0, 255});
            }
            draw_hud_details(
                scene.framebuffer(), cache, font, numbers.glyph_count() > 0 ? numbers : font, live,
                map_zoom,
                cursor_free && panel() == Panel::World ? hud_button_at(pointer_x, pointer_y) : -1);
            if (ask_event >= 0) {
                const int prompt = ask_pending.prompt;
                std::string line =
                    prompt >= 0 && static_cast<std::size_t>(prompt) < session.script_strings.size()
                        ? data::cp1252_to_utf8(std::string(
                              session.script_strings.at(static_cast<std::size_t>(prompt))))
                        : std::string("Answer?");
                line += " " + ask_typed + "_";
                game::draw_text(scene.framebuffer(), font, 8, 24, line,
                                render::Color{235, 225, 170, 255}, render::Color{0, 0, 0, 255});
            }
        }
        if (book_member >= 0) {
            const auto& reader = party[static_cast<std::size_t>(book_member)];
            const auto schools = schools_known(reader);
            int points = 0;
            if (!schools.empty()) {
                const auto school = schools[static_cast<std::size_t>(
                    std::clamp(book_school, 0, static_cast<int>(schools.size()) - 1))];
                for (const int id : reader.known_spells) {
                    const auto* spell = spell_stats.at(static_cast<std::size_t>(id));
                    if (spell != nullptr && spell->school == school) {
                        points = spell_skill_of(reader, *spell);
                        break;
                    }
                }
            }
            draw_book(controls, book_member, scene, font, cache, reader, spell_stats, book_school,
                      book_pick, readied[static_cast<std::size_t>(book_member)], points);
        }
        if (show_map) {
            draw_map_page(scene, session, camera.position, camera.forward(), map_tile_colors,
                          map_colors_ready, live.map_eye_rank(), battle);
        }
        if (show_quickref) {
            draw_quick_reference(scene, font, cache, party, stat_descriptions, gold, party_food);
        }
        if (panel() == Panel::Options) {
            int width = 0;
            int height = 0;
            SDL_GetWindowSize(window, &width, &height);
            const int scale = std::max(1, std::min(width / kWidth, height / kHeight));
            draw_options(controls, scene.framebuffer(), cache, font, scale, fullscreen, turn_based,
                         ini_always_run, ini_loud_music);
        } else if (panel() == Panel::GameMenu || panel() == Panel::Confirmation) {
            draw_game_menu(controls, scene.framebuffer(), cache, font, menu, slots_view.selected);
        } else if (panel() == Panel::Slots) {
            draw_save_selection(controls, scene.framebuffer(), cache, font, save_slots, slots_view,
                                false, menu.page == MenuPage::Save);
        }
        if (rest_screen && font.glyph_count() > 0) {
            // The camp: restmain's own panel, its three button slots worn
            // by restb1..restb3 and the exit plate, the food by the apple
            // and the hour on the green slab.
            blit(scene.framebuffer(), cache.icon("restmain"), 8, 8);
            // The 240 landscapes fit the 444 x 108 opening exactly. Map a
            // day onto the sequence at six game minutes per image.
            const auto phase = std::to_string(1000 + (clock.minutes() % game::kMinutesPerDay) / 6);
            blit(scene.framebuffer(), cache.icon("TERRA" + phase.substr(1)), 16, 26);
            blit(scene.framebuffer(), cache.icon("restb1"), 65, 241);
            blit(scene.framebuffer(), cache.icon("restb2"), 65, 271);
            blit(scene.framebuffer(), cache.icon("restb3"), 65, 301);
            blit(scene.framebuffer(), cache.icon("restexit"), 285, 308);
            game::draw_text(scene.framebuffer(), font, 34, 172,
                            std::to_string(party_food) + " food", render::Color{50, 35, 20, 255},
                            {0, 0, 0, 0});
            game::draw_text(scene.framebuffer(), font, 280, 170, clock.hhmm(),
                            render::Color{215, 210, 190, 255}, render::Color{0, 0, 0, 255});
            game::draw_text(scene.framebuffer(), font, 280, 191,
                            "day " + std::to_string(clock.day() + 1) + ", " +
                                std::string(clock.weekday()),
                            render::Color{190, 185, 170, 255}, render::Color{0, 0, 0, 255});
            // The plates ship blank; the game writes their words, so we do.
            const render::Color plate_word{55, 38, 22, 255};
            game::draw_text(scene.framebuffer(), font, 78, 249, "1 Rest 8 Hours", plate_word,
                            {0, 0, 0, 0});
            game::draw_text(scene.framebuffer(), font, 78, 279, "2 Rest until Dawn", plate_word,
                            {0, 0, 0, 0});
            game::draw_text(scene.framebuffer(), font, 78, 309, "3 Wait 1 Hour", plate_word,
                            {0, 0, 0, 0});
            game::draw_text(scene.framebuffer(), font, 322, 318, "Get Up (Esc)", plate_word,
                            {0, 0, 0, 0});
            game::draw_text(scene.framebuffer(), font, 52, 210, "the fire is lit",
                            render::Color{200, 195, 180, 255}, render::Color{0, 0, 0, 255});
        }
        if (chest_art >= 0 && font.glyph_count() > 0) {
            blit(scene.framebuffer(), cache.icon("CHEST0" + std::to_string(chest_art + 1)), 8, 8);
            const int line = font.height() + 2;
            int y = 40;
            std::string word;
            int x = 40;
            for (std::size_t i = 0; i <= chest_note.size(); ++i) {
                const char ch = i < chest_note.size() ? chest_note[i] : ' ';
                if (ch != ' ') {
                    word += ch;
                    continue;
                }
                const int width = font.text_width(word + " ");
                if (x + width > 420) {
                    x = 40;
                    y += line;
                }
                game::draw_text(scene.framebuffer(), font, x, y, word,
                                render::Color{225, 215, 180, 255}, render::Color{0, 0, 0, 255});
                x += width;
                word.clear();
            }
            game::draw_text(scene.framebuffer(), font, 40, 320, "any key closes the lid",
                            render::Color{170, 165, 150, 255}, render::Color{0, 0, 0, 255});
        }
        if (show_calendar) {
            // The calendar page: TIME_BG's own 360x300, centred in the
            // viewport, with the clock's words on it.
            blit(scene.framebuffer(), cache.icon("TIME_BG"), 8 + (460 - 360) / 2,
                 8 + (344 - 300) / 2);
            const int line = font.height() + 2;
            int y = 8 + (344 - 300) / 2 + 90;
            for (const std::string& text :
                 {"day " + std::to_string(clock.day() + 1) + ", " + std::string(clock.weekday()),
                  clock.hhmm()}) {
                game::draw_text(scene.framebuffer(), font,
                                kWidth / 2 - font.text_width(text) / 2 - 90 + 4, y, text,
                                render::Color{60, 42, 22, 255}, render::Color{0, 0, 0, 0});
                y += line;
            }
        }
        if (shown_member >= 0 || shown_pack >= 0 || open_shop >= 0) {
            draw_frame(scene, cache);
            draw_party_strip(scene, cache, party, {});
            draw_hud_details(scene.framebuffer(), cache, font,
                             numbers.glyph_count() ? numbers : font, live, map_zoom, -1);
        }
        if (shown_member >= 0 && open_shop < 0) {
            draw_sheet(controls, shown_member, scene, font, cache,
                       party[static_cast<std::size_t>(shown_member)], stat_descriptions,
                       clock.minutes(), award_texts, script_state.awards, sheet_page, item_stats);
        }
        if (open_shop >= 0 && open_shop < static_cast<int>(shops_here.size())) {
            advance_room(
                game::interior_video(face_of(*shops_here[static_cast<std::size_t>(open_shop)])));
        } else if (!room.video.empty()) {
            room = {};
            ambient.stop_room();
        }
        if (shown_pack < 0 && talking_to >= 0 && open_shop >= 0 &&
            open_shop < static_cast<int>(shops_here.size())) {
            const auto here = people_of(*shops_here[static_cast<std::size_t>(open_shop)]);
            if (talking_to < static_cast<int>(here.size())) {
                const auto person = here[static_cast<std::size_t>(talking_to)];
                auto house = *shops_here[static_cast<std::size_t>(open_shop)];
                house.picture = face_of(house);
                std::string hire;
                if (std::ranges::any_of(hirelings, [&](const auto& follower) {
                        return follower.npc_id == person.npc_id;
                    }))
                    hire = "Dismiss";
                else if (const auto* trade = professions.at(person.profession_id);
                         person.can_join && trade)
                    hire = "Hire " + std::to_string(trade->hire_cost) + "g/wk";
                draw_conversation(controls, scene, font, speech_font, cache, person.picture,
                                  game::talk_to(person, dialogue, personalities, trade_talk, clock,
                                                interface_words, party[0].name,
                                                game::face_is_female(party[0].face),
                                                standing_for(person.npc_id)),
                                  talk_answer, &house, here.size() > 1, hire);
            }
        } else if (shown_pack < 0 && open_shop >= 0 &&
                   open_shop < static_cast<int>(shops_here.size())) {
            data::BuildingStatsEntry shop = *shops_here[static_cast<std::size_t>(open_shop)];
            shop.picture = face_of(shop);
            if (std::cmp_greater_equal(shop_pick, shop_stock.size()))
                shop_pick = 0;
            if (const std::string inside = entrance_map_of(shop); !inside.empty()) {
                // The mouth of the dungeon, playing its own video, with one
                // choice to make.
                dress_service(scene, font, cache, shop);
                game::draw_text(scene.framebuffer(), font, 24, 300,
                                "Enter descends into " + data::cp1252_to_utf8(shop.name),
                                render::Color{235, 225, 170, 255}, render::Color{0, 0, 0, 255});

            } else if (shop.type == "Town Hall" || shop.type == "City Council") {
                dress_service(scene, font, cache, shop);
                const auto* head = bounty_of();
                const bool oracle = live.council_event(shop.id).has_value();
                if (oracle)
                    game::draw_text(scene.framebuffer(), font, 24, 275, "Enter   Visit the Oracle",
                                    {245, 220, 150, 255}, {0, 0, 0, 255});
                const int line2 = font.height() + 2;
                int y = 44;
                if (!oracle && head != nullptr) {
                    const int purse = head->level * 100;
                    game::draw_text(scene.framebuffer(), font, 24, y,
                                    "This month's bounty: " + data::cp1252_to_utf8(head->name) +
                                        ", " + std::to_string(purse) + " gold",
                                    render::Color{235, 225, 170, 255}, render::Color{0, 0, 0, 255});
                    y += line2;
                    std::string status;
                    if (bounty_month_paid == bounty_month()) {
                        status = "The purse is already paid this month.";
                    } else if (kills_this_month.contains(head->id)) {
                        status = "The head is taken - Enter claims the purse.";
                    } else {
                        status = "The head is still out there.";
                    }
                    game::draw_text(scene.framebuffer(), font, 24, y,
                                    shop_said.empty() ? status : shop_said,
                                    render::Color{200, 200, 200, 255}, render::Color{0, 0, 0, 255});
                }

            } else if (game::is_temple(shop)) {
                draw_temple(controls, scene, font, cache, shop, party, gold, shop_said);
            } else if (game::is_bank(shop)) {
                draw_bank(controls, scene, font, cache, shop, gold, bank_gold, shop_said);
            } else if (game::is_training(shop)) {
                draw_training(controls, scene, font, cache, shop, party, gold, shop_said);
            } else if (game::is_travel(shop)) {
                draw_travel(controls, scene, font, cache, shop, game::routes_of(shop, map_stats),
                            game::fare_of(shop), clock, gold, shop_said);
            } else if (!game::sells_goods(shop)) {
                draw_audience(controls, scene, font, cache, shop, people_of(shop), shop_said);
            } else {
                draw_shop(controls, scene, font, cache, shop, shop_stock, item_stats, gold,
                          shop_said, shop_pick);
            }
            auto& fb = scene.framebuffer();
            const auto button = [&](int slot, std::string_view label, Command command) {
                draw_panel_action(controls, fb, cache, font, slot, label, command);
            };
            button(0, "Leave", {Action::Close});
            if (!people_of(shop).empty())
                button(1, "Talk", {Action::Key, 't'});
            if (game::sells_goods(shop)) {
                button(2, "Pack", {Action::Key, 'i'});
                if (!shop_stock.empty())
                    button(3, "Buy", {Action::Confirm});
                button(4, "Repair", {Action::Key, 'f'});
                button(5, "Identify", {Action::Key, 'y'});
                if (shop.type.ends_with("Guild")) {
                    game::draw_text(fb, font, 516, 314, "Join guild", {255, 224, 145, 255},
                                    {0, 0, 0, 255});
                    controls.add({482, 308, 148, 34}, {Action::Key, 'j'});
                }
            } else if (game::is_temple(shop)) {
                button(2, "Donate", {Action::Key, '5'});
            } else if (!entrance_map_of(shop).empty()) {
                button(2, "Enter", {Action::Confirm});
            } else if (shop.type == "Town Hall" || shop.type == "City Council") {
                button(2, live.council_event(shop.id) ? "Oracle" : "Claim", {Action::Confirm});
            }
        }
        if (shown_pack >= 0) {
            controls.reset(Panel::Pack);
            const auto who = static_cast<std::size_t>(shown_pack);
            int sale_offer = -1;
            if (open_shop >= 0) {
                if (const auto* under = packs[who].at(pack_cursor_x, pack_cursor_y);
                    under != nullptr) {
                    if (const auto* row = item_stats.at(static_cast<std::size_t>(under->item_id));
                        row != nullptr) {
                        const int offer = game::offer_price(*row);
                        const int sweet = row->value - offer;
                        sale_offer = std::min(row->value,
                                              offer + sweet * (row->value - haggled(row->value)) /
                                                          std::max(1, row->value));
                    }
                }
            }
            draw_pack(controls, shown_pack, scene, font, cache, party[who], packs[who], item_stats,
                      standard_bonuses, special_bonuses, show_worn, open_shop >= 0, pack_cursor_x,
                      pack_cursor_y, sale_offer);
        }
        // A thing behind a wall is not being looked at, whatever the aim says.
        auto visible = [&](const render::Vec3& at) {
            render::ScreenVertex p;
            if (!scene.project_point(at, p) || !scene.on_screen(p)) {
                return false;
            }
            return scene.framebuffer().depth_at(static_cast<int>(p.x), static_cast<int>(p.y)) >=
                   p.z - 0.0005f;
        };
        // A face with a script on it names itself, which the inspect panel
        // shows the same way it names a monster. An establishment's door
        // names the establishment, from the design table's own row.
        const bool showing_world = panel() == Panel::World;
        const bool pointing =
            showing_world && (!cursor_free || kWorldView.contains(pointer_x, pointer_y));
        std::string named;
        if (pointing && aimed.found() && !aimed_decoration) {
            if (const std::uint32_t row = session.script.building_of(aimed.event_id); row != 0) {
                for (const auto* shop : shops_here) {
                    if (static_cast<std::uint32_t>(shop->id) == row) {
                        named = data::cp1252_to_utf8(shop->name);
                        break;
                    }
                }
            }
            if (named.empty()) {
                named = game::face_name(session, aimed.event_id);
            }
        }
        if (pointing && input.inspecting) {
            draw_panel(scene, font,
                       game::inspect(session, monster_stats, item_stats, spell_stats,
                                     camera.position, pointer_ray(), visible, &battle));
        }

        if (beaconing && font.glyph_count() > 0) {
            const int line = font.height() + 2;
            int y = kHeight / 2 - (static_cast<int>(beacons.size()) + 2) * line / 2;
            game::draw_text(scene.framebuffer(), font, kWidth / 2 - 90, y - line,
                            "The beacons stand at:", render::Color{225, 220, 190, 255},
                            render::Color{0, 0, 0, 255});
            std::size_t shown = 0;
            for (; shown < beacons.size() && shown < 8; ++shown) {
                std::string label = beacons[shown].map;
                for (const auto& m : map_stats.entries()) {
                    if (m.file_name == beacons[shown].map && !m.name.empty()) {
                        label = m.name;
                        break;
                    }
                }
                game::draw_text(scene.framebuffer(), font, kWidth / 2 - 90, y,
                                std::to_string(shown + 1) + "  " + data::cp1252_to_utf8(label),
                                render::Color{230, 230, 230, 255}, render::Color{0, 0, 0, 255});
                y += line;
            }
            if (static_cast<int>(beacons.size()) < beacon_capacity) {
                game::draw_text(scene.framebuffer(), font, kWidth / 2 - 90, y,
                                std::to_string(shown + 1) + "  set a new marker here",
                                render::Color{190, 215, 190, 255}, render::Color{0, 0, 0, 255});
            }
        }
        if (street_talk >= 0 && font.glyph_count() > 0) {
            world::SessionNpc passerby;
            passerby.name = street_name;
            passerby.npc_id = 100000 + street_talk;
            passerby.profession = "Peasant";
            passerby.personality = "Peasant";
            draw_conversation(controls, scene, font, speech_font, cache, 0,
                              game::talk_to(passerby, dialogue, personalities, trade_talk, clock,
                                            interface_words, party[0].name,
                                            game::face_is_female(party[0].face),
                                            standing_for(passerby.npc_id)),
                              talk_answer);
        }
        if (porting && font.glyph_count() > 0) {
            const int line = font.height() + 2;
            int y = kHeight / 2 - static_cast<int>(visited_towns.size()) * line / 2;
            game::draw_text(scene.framebuffer(), font, kWidth / 2 - 80, y - line * 2,
                            "The portal reaches:", render::Color{225, 220, 190, 255},
                            render::Color{0, 0, 0, 255});
            for (std::size_t i = 0; i < visited_towns.size() && i < 9; ++i) {
                std::string label = visited_towns[i];
                for (const auto& m : map_stats.entries()) {
                    if (m.file_name == visited_towns[i] && !m.name.empty()) {
                        label = m.name;
                        break;
                    }
                }
                game::draw_text(scene.framebuffer(), font, kWidth / 2 - 80, y,
                                std::to_string(i + 1) + "  " + data::cp1252_to_utf8(label),
                                render::Color{230, 230, 230, 255}, render::Color{0, 0, 0, 255});
                y += line;
            }
        }
        if (show_journal && shown_member < 0 && shown_pack < 0 && open_shop < 0) {
            draw_journal(scene, font, quest_texts, award_texts, script_state.bits,
                         script_state.awards, autonote_texts, script_state.autonotes,
                         script_state.resolved_quests, journal_page);
        }
        if (panel() == Panel::Directory)
            draw_directory(controls, scene, font, session, clock, trade_talk, shops_here,
                           directory_page);
        if (showing_world)
            draw_status(scene.framebuffer(), font, live, pointer_x, pointer_y,
                        !pick_up_message.empty() && frame_ms - pick_up_shown < 3000
                            ? pick_up_message
                            : named);

        if (!script_item_state.pending.empty() && startup.world_active()) {
            const int notice_y = shown_pack >= 0 ? 410 : kHeight - 34;
            game::draw_text(scene.framebuffer(), font, 12, notice_y,
                            "Rewards waiting for pack space: " +
                                std::to_string(script_item_state.pending.size()),
                            render::Color{255, 236, 170, 255}, render::Color{0, 0, 0, 255});
        }
        auto& fb = scene.framebuffer();
        if (panel() == Panel::Question)
            controls.button(fb, font, {12, 54, 128, 31}, "Submit", {Action::Confirm});
        if (panel() == Panel::World && turn_based)
            controls.add(kHudHourglass, {Action::Key, '.'});
        if (panel() == Panel::Map || panel() == Panel::Calendar)
            controls.button(fb, font, {490, 408, 128, 30}, "Close", {Action::Close});
        if (panel() == Panel::Journal) {
            controls.button(fb, font, {246, 450, 102, 26}, "< Prev", {Action::Previous});
            controls.button(fb, font, {352, 450, 102, 26}, "Next >", {Action::Next});
            controls.button(fb, font, {460, 450, 150, 26}, "J Close", {Action::Close});
        }
        if ((panel() == Panel::Pack || (panel() == Panel::Sheet && sheet_page == 1)) &&
            !pick_up_message.empty() && frame_ms - pick_up_shown < 2300) {
            blit(fb, cache.icon("FOOTER"), kHudStrip.x, kHudStrip.y);
            draw_status(fb, font, live, -1, -1, pick_up_message);
        }
        if (panel() == Panel::Travel) {
            for (int i = 0; i < 4 && std::cmp_less(i, overland.size()); ++i)
                controls.add({120, 172 + i * 31, 405, 27}, {Action::Key, '1' + i});
            controls.add({120, 307, 405, 40}, {Action::Close});
        }
        if (panel() == Panel::Portal || panel() == Panel::Beacon) {
            const bool beacon = panel() == Panel::Beacon;
            const int count = static_cast<int>(beacon ? beacons.size() : visited_towns.size());
            const int line = font.height() + 2;
            const int y = kHeight / 2 - (count + (beacon ? 2 : 0)) * line / 2;
            const int rows = beacon ? std::min(count, 8) + (count < beacon_capacity ? 1 : 0)
                                    : std::min(count, 9);
            for (int i = 0; i < rows; ++i)
                controls.add({226, y + i * line, 390, line}, {Action::Key, '1' + i});
            controls.button(fb, font, {484, 408, 128, 30}, "Cancel", {Action::Close});
        }
        if (!overland.empty() || show_victory)
            draw_campaign_panel(scene.framebuffer(), font, overland, show_victory, clock.day() + 1);
        game::draw_script_message(scene.framebuffer(), font, script_message);

        present_frame();
    }

    movie.release();
    // Every audio stream must be released while SDL audio is still up:
    // SDL_Quit tears the streams down itself, and the mixers' destructors
    // would otherwise free what SDL already freed.
    music.stop();
    ambient.stop();
    SDL_DestroyTexture(screen);
    if (smoke_mode != 0 && smoke_failures > 0) {
        return 1;
    }
    return 0;
}

}  // namespace starhaven::application
