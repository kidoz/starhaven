// Tests for the shared camera and scene renderer.
//
// Everything here is synthetic geometry; no game data is involved.
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>

#include "core/render/scene.hpp"
#include "presentation/controls.hpp"
#include "presentation/environment.hpp"
#include "presentation/menus.hpp"

using namespace starhaven::render;

TEST_CASE("a default camera looks down -Z", "[scene]") {
    Camera c;
    const Vec3 f = c.forward();
    REQUIRE(std::abs(f.x) < 1e-5f);
    REQUIRE(std::abs(f.y) < 1e-5f);
    REQUIRE(f.z < -0.99f);
}

TEST_CASE("forward_flat drops the vertical component", "[scene]") {
    Camera c;
    c.pitch = 1.0f;  // looking well upward
    const Vec3 flat = c.forward_flat();
    REQUIRE(std::abs(flat.y) < 1e-5f);
    // Still unit length in the horizontal plane, so walking speed is unaffected
    // by where the camera is looking.
    REQUIRE(std::abs(std::sqrt(flat.x * flat.x + flat.z * flat.z) - 1.0f) < 1e-5f);
}

TEST_CASE("yaw turns the camera in the horizontal plane", "[scene]") {
    Camera c;
    c.yaw = radians(90.0f);
    const Vec3 f = c.forward();
    REQUIRE(f.x > 0.99f);  // yaw 90 degrees faces +X
    REQUIRE(std::abs(f.z) < 1e-5f);
}

TEST_CASE("a point in front of the camera projects into the view", "[scene]") {
    SceneRenderer scene(640, 480);
    Camera c;
    c.position = {0, 0, 0};
    scene.begin(c, {0, 0, 0, 255});

    ScreenVertex sv;
    // Straight ahead, so it lands at the centre of the screen.
    REQUIRE(scene.project_point({0, 0, -1000}, sv));
    REQUIRE(std::abs(sv.x - 320.0f) < 1.0f);
    REQUIRE(std::abs(sv.y - 240.0f) < 1.0f);
}

TEST_CASE("a point behind the camera does not project", "[scene]") {
    SceneRenderer scene(640, 480);
    Camera c;
    scene.begin(c, {0, 0, 0, 255});
    ScreenVertex sv;
    REQUIRE_FALSE(scene.project_point({0, 0, 1000}, sv));
}

TEST_CASE("begin clears the framebuffer to the requested colour", "[scene]") {
    SceneRenderer scene(8, 4);
    Camera c;
    scene.begin(c, {10, 20, 30, 255});
    const auto px = scene.framebuffer().color();
    REQUIRE(px[0] == 10);
    REQUIRE(px[1] == 20);
    REQUIRE(px[2] == 30);
}

TEST_CASE("an untextured triangle still fills pixels", "[scene]") {
    // A missing texture must not silently drop geometry.
    SceneRenderer scene(64, 64);
    Camera c;
    scene.begin(c, {0, 0, 0, 255});

    const std::array<Vec3, 3> tri = {Vec3{-500, 500, -600}, Vec3{500, 500, -600},
                                     Vec3{0, -500, -600}};
    const std::array<Vec2, 3> uv = {Vec2{0, 0}, Vec2{1, 0}, Vec2{0, 1}};
    scene.draw_triangle(tri, uv, 1.0f, Texture{}, WrapMode::Clamp, false);

    const auto px = scene.framebuffer().color();
    bool any = false;
    for (std::size_t i = 0; i < px.size(); i += 4) {
        if (px[i] != 0) {
            any = true;
            break;
        }
    }
    REQUIRE(any);
}

TEST_CASE("a billboard with no texture draws nothing", "[scene]") {
    SceneRenderer scene(64, 64);
    Camera c;
    scene.begin(c, {0, 0, 0, 255});
    scene.draw_billboard({0, 0, -500}, 100, 100, Texture{});
    const auto px = scene.framebuffer().color();
    for (std::size_t i = 0; i < px.size(); i += 4) {
        REQUIRE(px[i] == 0);
    }
}

TEST_CASE("world points preserve full color and scene depth", "[scene]") {
    SceneRenderer scene(64, 48);
    const Camera camera;
    scene.begin(camera, {0, 0, 0});
    scene.framebuffer().clear_depth(0.5f);
    REQUIRE_FALSE(scene.draw_point({0, 0, -10}, {99, 51, 7}));
    REQUIRE(scene.draw_point({0, 0, -1.5f}, {99, 51, 7}));
    const auto pixels = scene.framebuffer().color();
    constexpr std::size_t kCenter = (std::size_t{24} * 64 + 32) * 4;
    REQUIRE(pixels[kCenter] == 99);
    REQUIRE(pixels[kCenter + 1] == 51);
    REQUIRE(pixels[kCenter + 2] == 7);
    REQUIRE(pixels[kCenter + 3] == 255);
    std::size_t colored = 0;
    for (std::size_t i = 0; i < pixels.size(); i += 4)
        colored += pixels[i] != 0 ? 1U : 0U;
    REQUIRE(colored == 1);
    for (const auto depth : scene.framebuffer().depth())
        REQUIRE(depth == 0.5f);
    REQUIRE_FALSE(scene.draw_point({0, 0, -1.5f}, {1, 2, 3, 0}));
    REQUIRE(pixels[kCenter] == 99);
}

TEST_CASE("world points clip safely before pixel conversion", "[scene]") {
    SceneRenderer scene(64, 48);
    const Camera camera;
    scene.begin(camera, {0, 0, 0});
    const std::array points{
        Vec3{0, 0, 1},
        Vec3{0, 0, -0.5f},
        Vec3{0, 0, -40000},
        Vec3{1000, 0, -10},
        Vec3{0, -1000, -10},
        Vec3{std::numeric_limits<float>::infinity(), 0, -10},
        Vec3{0, std::numeric_limits<float>::quiet_NaN(), -10},
    };
    for (const auto point : points)
        REQUIRE_FALSE(scene.draw_point(point, {255, 255, 255}));
    for (const auto depth : scene.framebuffer().depth())
        REQUIRE(depth == 1);
    const auto pixels = scene.framebuffer().color();
    for (std::size_t i = 0; i < pixels.size(); i += 4)
        REQUIRE(pixels[i] == 0);
}

TEST_CASE("projection, picking rays and clipping share the inset play area", "[scene]") {
    SceneRenderer scene(640, 480, {8, 8, 460, 344});
    Camera camera;
    camera.yaw = 0.37f;
    camera.pitch = -0.24f;
    scene.begin(camera, {0, 0, 0, 255});
    ScreenVertex p;
    REQUIRE(scene.project_point(camera.forward() * 300, p));
    REQUIRE(std::abs(p.x - 238) < 0.001f);
    REQUIRE(std::abs(p.y - 180) < 0.001f);
    for (const float x : {8.5f, 238.f, 467.5f})
        for (const float y : {8.5f, 180.f, 351.5f}) {
            REQUIRE(scene.project_point(scene.ray(x, y) * 20, p));
            REQUIRE(scene.on_screen(p));
            REQUIRE(std::abs(p.x - x) < 0.001f);
            REQUIRE(std::abs(p.y - y) < 0.001f);
        }
    REQUIRE_FALSE(scene.draw_point(scene.ray(472, 160) * 10, {255, 0, 0}));
    REQUIRE_FALSE(scene.draw_point(scene.ray(50, 355) * 10, {255, 0, 0}));
    REQUIRE(scene.draw_point(camera.forward() * 10, {255, 0, 0}));
}

TEST_CASE("oversized triangles stay inside the world viewport including their depth", "[scene]") {
    SceneRenderer scene(32, 24, {5, 3, 20, 16});
    const std::array<Vec3, 3> points = {{{-200, -200, -10}, {200, -200, -10}, {0, 200, -10}}};
    const std::array<Vec2, 3> uv{};
    Texture tex;
    REQUIRE(Texture::create(1, 1, {255, 255, 255, 255}, tex));
    const Texture empty;
    for (const auto& texture : {tex, empty}) {
        scene.begin({}, {0, 0, 0, 255});
        scene.draw_triangle(points, uv, 1, texture, WrapMode::Clamp, false);
        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 32; ++x) {
                const bool inside = x >= 5 && x < 25 && y >= 3 && y < 19;
                REQUIRE((scene.framebuffer().depth_at(x, y) < 1) == inside);
                REQUIRE((scene.framebuffer().color()[4 * static_cast<std::size_t>(y * 32 + x)] >
                         0) == inside);
            }
    }
}

TEST_CASE("water fills a shoreline mask without painting over the bank", "[scene]") {
    SceneRenderer scene(32, 24);
    // Looking south, east is on the left. Keep the opaque UV there.
    const std::array<Vec3, 3> points = {{{20, -20, -10}, {-20, -20, -10}, {0, 20, -10}}};
    const std::array<Vec2, 3> uv = {{{0, 0}, {1, 0}, {0.5f, 1}}};
    const std::array<float, 3> shade{1, 1, 1};
    Texture bank;
    Texture water;
    REQUIRE(Texture::create(2, 1, {200, 0, 0, 255, 0, 0, 0, 0}, bank));
    REQUIRE(Texture::create(1, 1, {0, 0, 200, 255}, water));
    scene.begin({}, {0, 255, 0, 255});
    scene.draw_lit_triangle(points, uv, shade, bank, WrapMode::Repeat, false);
    const auto& fb = scene.framebuffer();
    REQUIRE(fb.depth_at(9, 12) < 1);
    REQUIRE(fb.depth_at(23, 12) == 1);
    scene.draw_lit_triangle(points, uv, shade, water, WrapMode::Repeat, false);
    CHECK(fb.color()[std::size_t{4} * (12 * 32 + 9)] == 200);
    CHECK(fb.color()[std::size_t{4} * (12 * 32 + 23) + 2] == 200);
    CHECK(fb.depth_at(23, 12) < 1);
}

TEST_CASE("sky follows world directions at the horizon, seam and poles", "[scene]") {
    using starhaven::presentation::sky_uv;
    CHECK(sky_uv({0, 0, -1}).v == 0.5f);
    CHECK(sky_uv({0, 1, -1}).v < 0.5f);
    CHECK(sky_uv({0, -1, -1}).v > 0.5f);
    CHECK(sky_uv({0, 1, 0}).v == 0);
    CHECK(sky_uv({0, -1, 0}).v == 1);
    CHECK(sky_uv({-0.001f, 0, -1}).u > 0.99f);
    CHECK(sky_uv({0.001f, 0, -1}).u < 0.01f);
    CHECK(std::abs(sky_uv({1, 0, -1}).u - 0.5f) < 0.001f);
}

TEST_CASE("indoor lighting uses map Z as height, falls off and saturates", "[scene]") {
    using namespace starhaven::presentation;
    IndoorLighting indoor;
    indoor.lights = {{0, 0, 100, 31, 10}, {0, 0, 100, 31, 0}};
    CHECK(irradiance(indoor.lights, {0, 100, 0}) == 1);
    CHECK(irradiance(indoor.lights, {10, 100, 0}) == 0.5f);
    CHECK(irradiance(indoor.lights, {20, 100, 0}) == 0);
    CHECK(irradiance(indoor.lights, {0, 0, 100}) == 0);
    const SpriteLighting sprites{1, &indoor};
    CHECK(sprites.at({0, 100, 0}) == 1);
    CHECK(sprites.at({0, 0, 0}) == 0.45f);
    CHECK(SpriteLighting{0.25f}.at({0, 100, 0}) == 0.25f);
}

TEST_CASE("projected cell width follows depth and the active viewport", "[scene]") {
    SceneRenderer scene(640, 480, {8, 8, 460, 344});
    scene.begin({}, {});
    const float span = scene.pixel_span({0, 0, -10}, 10);
    CHECK(std::abs(span - 172 * std::sqrt(3.0f)) < 0.001f);
    CHECK(scene.pixel_span({0, 0, -20}, 10) == span / 2);
}

TEST_CASE("haze uses camera distance and preserves clear depth and interface pixels", "[scene]") {
    SceneRenderer scene(12, 10, {2, 1, 8, 8});
    scene.begin({}, {19, 22, 25, 255});
    auto& fb = scene.framebuffer();
    const auto draw = [&](int x, float distance) {
        ScreenVertex p;
        REQUIRE(scene.project_point({0, 0, -distance}, p));
        const auto left = static_cast<float>(x);
        fb.draw_triangle({left, 2, p.z}, {left + 2, 2, p.z}, {left, 4, p.z}, false);
    };
    draw(2, 5);
    draw(4, 20);
    draw(6, 40);
    const auto depth = fb.depth_at(4, 2);
    scene.haze({15, 45, 95, 255}, 10, 30, 1);
    const auto red = [&](std::size_t x) { return fb.color()[(24 + x) * 4]; };
    CHECK(red(2) == 255);
    CHECK(red(4) == 135);
    CHECK(red(6) == 15);
    CHECK(red(8) == 19);
    CHECK(red(1) == 19);
    CHECK(fb.depth_at(4, 2) == depth);
}

TEST_CASE("indoor face samples are shared across adjacent triangles", "[scene]") {
    starhaven::world::BlvMap map;
    map.faces.resize(2);
    for (auto& face : map.faces)
        face.vertex_count = 3;
    map.faces[0].vertex_ids = {0, 1, 2};
    map.faces[1].vertex_ids = {1, 3, 2};
    starhaven::presentation::IndoorLighting baked;
    baked.vertices.assign(4, 0);
    baked.centers = {0, 1};
    baked.smooth(map);
    CHECK(baked.vertices == std::vector<float>{0, 0.125f, 0.125f, 0.25f});
}

TEST_CASE("actor motion follows displacement, freezes and holds a death pose", "[scene]") {
    using starhaven::presentation::ActorPose;
    using Kind = ActorPose::Kind;
    ActorPose pose;
    REQUIRE(pose.advance(Kind::Stand, {}, 0, 2));
    CHECK(pose.frame() == 14);
    CHECK(pose.advance(Kind::Stand, {1, 0, 0}, 0.1f, 2));
    CHECK(pose.kind == Kind::Walk);
    CHECK(pose.facing(1.0f) == 0.0f);
    CHECK_FALSE(pose.advance(Kind::Stand, {1, 0, 1}, 0.1f, 2));
    CHECK(pose.facing(0.0f) > 1.5f);
    CHECK_FALSE(pose.advance(Kind::Stand, {1, 0, 1}, 0, 2));
    CHECK(pose.facing(0.0f) > 1.5f);
    CHECK(pose.kind == Kind::Walk);
    CHECK(pose.advance(Kind::Stand, {1, 0, 1}, 0.1f, 2));
    CHECK(pose.facing(0.75f) == 0.75f);
    CHECK(pose.advance(Kind::Wince, {1, 0, 0}, 0.1f, 2));
    CHECK(pose.frame() == 0);
    CHECK(pose.advance(Kind::Death, {1, 0, 0}, 0.1f, 2));
    pose.duration = 6;
    CHECK(pose.frame() == 0);
    CHECK_FALSE(pose.advance(Kind::Death, {1, 0, 0}, 1.0f, 2));
    CHECK(pose.frame() == 5);
    ActorPose restored;
    REQUIRE(restored.advance(Kind::Death, {}, 0, 0));
    restored.duration = 6;
    CHECK(restored.frame() == 5);
}

TEST_CASE("spell impacts cover a single cycle and clamp at both ends", "[scene]") {
    using starhaven::presentation::impact_frame;
    CHECK(impact_frame(-1, 15) == 0);
    CHECK(impact_frame(0.2f, 16) == 8);
    CHECK(impact_frame(0.4f, 16) == 15);
    CHECK(impact_frame(1, 0) == 0);
}

TEST_CASE("pointer regions are modal, half-open and paint ordered", "[scene]") {
    using namespace starhaven::presentation;
    Controls controls;
    controls.reset(Panel::Pack);
    controls.add({9, 60, 448, 288}, {Action::Cell, 1});
    controls.add({9, 60, 32, 32}, {Action::Cell, 0});
    REQUIRE(controls.hit(Panel::Pack, 9, 60).value_or(Command{Action::Close, -1}).value == 0);
    REQUIRE(controls.hit(Panel::Pack, 41, 60).value_or(Command{Action::Close, -1}).value == 1);
    CHECK_FALSE(controls.hit(Panel::Pack, 457, 60));
    CHECK_FALSE(controls.hit(Panel::Pack, 9, 348));
    CHECK_FALSE(controls.hit(Panel::Book, 9, 60));
    controls.reset(Panel::Book);
    CHECK_FALSE(controls.hit(Panel::Book, 9, 60));
}

TEST_CASE("a fading billboard blends with distant scenery and respects nearer depth", "[scene]") {
    SceneRenderer scene(64, 64);
    scene.begin(Camera{}, {0, 0, 200, 255});
    Texture tree;
    REQUIRE(Texture::create(1, 1, {200, 0, 0, 255}, tree));
    const auto pixels = scene.framebuffer().color();
    constexpr auto kCenter = 4 * (32 * 64 + 32);
    scene.draw_billboard({0, -100, -200}, 200, 200, tree, 1, false, 0);
    REQUIRE(scene.framebuffer().depth_at(32, 32) == 1);
    scene.draw_billboard({0, -100, -200}, 200, 200, tree, 1, false, 0.5f);
    REQUIRE(pixels[kCenter] == 100);
    REQUIRE(pixels[kCenter + 2] == 100);
    scene.draw_billboard({0, -100, -400}, 200, 200, tree);
    REQUIRE(pixels[kCenter + 2] == 100);
}

TEST_CASE("menu targets match the painted controls and leave the gaps inert", "[scene]") {
    using namespace starhaven::presentation;
    CHECK(plate_at(true, 482, 9) == 0);
    CHECK(plate_at(true, 616, 53) == 0);
    CHECK(plate_at(true, 617, 53) == -1);
    CHECK(plate_at(true, 500, 60) == -1);
    CHECK(plate_at(true, 482, 239) == 3);
    CHECK(plate_at(false, 240, 178) == -1);
    CHECK(plate_at(false, 300, 225) == 3);
    CHECK(plate_at(false, 120, 280) == 4);
    CHECK(hud_button_at(536, 275) == 1);
    CHECK(hud_button_at(609, 429) == 7);
    CHECK(hud_button_at(614, 278) == 3);
    CHECK(hud_button_at(605, 385) == -1);
    CHECK(gauge_bounds(0, false).contains(93, 383));
    CHECK(gauge_bounds(1, true).contains(220, 460));
    CHECK(gauge_bounds(2, false).x == 319);
    CHECK(gauge_bounds(3, true).x == 440);
    CHECK_FALSE(gauge_bounds(3, true).contains(440, 461));
    CHECK(portrait_at(22, 380) == 0);
    CHECK(portrait_at(22, 361) == -1);
    CHECK(portrait_at(419, 458) == 3);
    CHECK(hud_button_at(614, 250) == -1);
    CHECK(hud_button_at(603, 50) == 9);
}

TEST_CASE("game menu focus wraps by column and cancellation steps back one panel", "[scene]") {
    using namespace starhaven::presentation;
    GameMenu menu;
    menu.open();
    menu.move(0, -1);
    CHECK(menu.focus == 4);
    menu.move(1, 0);
    CHECK(menu.focus == 5);
    menu.move(0, 1);
    CHECK(menu.focus == 1);
    menu.page = MenuPage::Overwrite;
    menu.back();
    CHECK(menu.page == MenuPage::Save);
    menu.back();
    CHECK(menu.page == MenuPage::Main);
    menu.back();
    CHECK(menu.page == MenuPage::Closed);
}

TEST_CASE("both save lists scroll through all nine slots within seven rows", "[scene]") {
    using namespace starhaven::presentation;
    SlotMenu slots;
    slots.open(9);
    CHECK(slots.first == 3);
    slots.message = "empty";
    slots.select(10);
    CHECK(slots.message.empty());
    CHECK(slots.first == 1);
    CHECK(slots.selected == 1);
    slots.select(0);
    CHECK(slots.selected == 9);
    CHECK(slots.first == 3);
    slots.select(2);
    CHECK(slots.first == 2);
    CHECK(SlotLayout(true).row(0).contains(120, 266));
    CHECK(SlotLayout(false).row(6).contains(75, 328));
    CHECK(SlotLayout(true).cancel().contains(488, 378));
    CHECK(SlotLayout(false).accept().contains(307, 320));
}

TEST_CASE("display precision replicates RGB565 bits and retains alpha", "[scene]") {
    Framebuffer frame(1, 1);
    frame.clear({175, 122, 243, 37});
    for (int pass = 0; pass < 2; ++pass) {
        frame.quantize_rgb565();
        CHECK(frame.color()[0] == 173);
        CHECK(frame.color()[1] == 121);
        CHECK(frame.color()[2] == 247);
        CHECK(frame.color()[3] == 37);
    }
}

TEST_CASE("outdoor horizon, visibility and picking share the calibrated projection", "[scene]") {
    SceneRenderer scene(640, 480, {8, 8, 460, 344});
    Camera view;
    scene.begin(view, {}, starhaven::presentation::kOutdoorLens);
    ScreenVertex p;
    REQUIRE(scene.project_point(view.forward() * 1000, p));
    CHECK(std::abs(p.x - 238) < 0.01f);
    CHECK(std::abs(p.y - 160) < 0.01f);
    for (float y : {8.5f, 160.f, 351.5f}) {
        const auto at = scene.ray(140, y) * 500;
        CHECK(scene.might_see(at, 1));
        REQUIRE(scene.project_point(at, p));
        CHECK(std::abs(p.x - 140) < 0.01f);
        CHECK(std::abs(p.y - y) < 0.01f);
    }
}
