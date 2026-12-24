// Tests for the shared camera and scene renderer.
//
// Everything here is synthetic geometry; no game data is involved.
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>

#include "core/render/scene.hpp"
#include "presentation/environment.hpp"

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
