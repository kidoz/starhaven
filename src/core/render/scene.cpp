#include "core/render/scene.hpp"

#include <array>
#include <cmath>
#include <fstream>
#include <string>

namespace starhaven::render {

void SceneRenderer::begin(const Camera& camera, Color clear_color, Lens lens) {
    view_ = camera.view();
    projection_ = Camera::projection(static_cast<float>(viewport().width) /
                                         static_cast<float>(viewport().height),
                                     lens.vertical_fov);
    projection_(2, 1) = 2.0f * lens.shift_y;
    view_projection_ = projection_ * view_;
    billboard_right_ = camera.right();

    framebuffer_.clear(clear_color);
    framebuffer_.clear_depth(1.0f);
}

bool SceneRenderer::project(const Mat4& transform, Vec3 point, float r, float g, float b, Vec2 uv,
                            ScreenVertex& out) const {
    const Vec4 clip = transform * Vec4{point.x, point.y, point.z, 1.0f};
    if (clip.w <= 0.0001f) {
        return false;  // behind or through the camera
    }
    const float inv_w = 1.0f / clip.w;
    const auto view = viewport();
    out.x = static_cast<float>(view.x) +
            (clip.x * inv_w * 0.5f + 0.5f) * static_cast<float>(view.width);
    out.y = static_cast<float>(view.y) +
            (1.0f - (clip.y * inv_w * 0.5f + 0.5f)) * static_cast<float>(view.height);
    out.z = clip.z * inv_w;
    out.r = r;
    out.g = g;
    out.b = b;
    out.u = uv.u;
    out.v = uv.v;
    // The rasterizer needs 1/w for perspective-correct interpolation, and this
    // is the only place it is known.
    out.inv_w = inv_w;
    return true;
}

bool SceneRenderer::project_point(Vec3 world, ScreenVertex& out) const {
    return project(view_projection_, world, 1.0f, 1.0f, 1.0f, {0.0f, 0.0f}, out);
}

bool SceneRenderer::on_screen(const ScreenVertex& point) const {
    const auto view = viewport();
    return point.z >= 0 && point.z < 1 && point.x >= static_cast<float>(view.x) &&
           point.x < static_cast<float>(view.right()) && point.y >= static_cast<float>(view.y) &&
           point.y < static_cast<float>(view.bottom());
}

Vec3 SceneRenderer::ray(float x, float y) const {
    const auto view = viewport();
    const float fx =
        (x - static_cast<float>(view.x)) * 2.0f / static_cast<float>(view.width) - 1.0f;
    const float fy =
        1.0f - (y - static_cast<float>(view.y)) * 2.0f / static_cast<float>(view.height);
    const auto axis = [&](int row) { return Vec3{view_(0, row), view_(1, row), view_(2, row)}; };
    return axis(0) * (fx / projection_(0, 0)) +
           axis(1) * ((fy + projection_(2, 1)) / projection_(1, 1)) - axis(2);
}

float SceneRenderer::pixel_span(Vec3 center, float size) const {
    const auto point = view_ * Vec4{center.x, center.y, center.z, 1};
    return 0.5f * static_cast<float>(viewport().height) * projection_(1, 1) * size /
           std::max(-point.z, 1.0f);
}

void SceneRenderer::haze(Color horizon, float start, float end, float strength) {
    if (start <= 0 || end <= start || strength <= 0)
        return;
    const auto view = viewport();
    const auto depths = framebuffer_.depth();
    const auto rgba = framebuffer_.color();
    const float a = projection_(3, 2);
    const float b = projection_(2, 2);
    const float cutoff = a / start - b;
    const float scale = 1 / (end - start);
    const float opacity = std::min(strength, 1.0f);
    for (int y = view.y; y < view.bottom(); ++y) {
        for (int x = view.x; x < view.right(); ++x) {
            const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                           static_cast<std::size_t>(x);
            const float depth = depths[i];
            if (depth <= cutoff || depth >= 1)
                continue;
            const float t = std::clamp((a / (depth + b) - start) * scale, 0.0f, 1.0f);
            const float amount = t * t * (3 - 2 * t) * opacity;
            const auto blend = [amount](std::uint8_t from, std::uint8_t to) {
                // Both channels are nonnegative and amount is in [0,1].
                const auto source = static_cast<float>(from);
                return static_cast<std::uint8_t>(
                    std::round(source + amount * (static_cast<float>(to) - source)));
            };
            rgba[i * 4] = blend(rgba[i * 4], horizon.r);
            rgba[i * 4 + 1] = blend(rgba[i * 4 + 1], horizon.g);
            rgba[i * 4 + 2] = blend(rgba[i * 4 + 2], horizon.b);
        }
    }
}

bool SceneRenderer::draw_point(Vec3 world, Color color) {
    ScreenVertex point;
    if (color.a == 0 || !project_point(world, point) || !on_screen(point))
        return false;
    const auto x = static_cast<int>(point.x);
    const auto y = static_cast<int>(point.y);
    if (point.z >= framebuffer_.depth_at(x, y))
        return false;
    const auto offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                         static_cast<std::size_t>(x)) *
                        4;
    const auto pixels = framebuffer_.color();
    pixels[offset] = color.r;
    pixels[offset + 1] = color.g;
    pixels[offset + 2] = color.b;
    pixels[offset + 3] = 255;
    return true;
}

bool SceneRenderer::might_see(Vec3 center, float radius) const {
    // View space: the camera looks down -z, so a sphere wholly at positive
    // z is behind the eye. Sideways, the frustum widens with depth by the
    // projection's own field; comparing against that width plus
    // the radius errs toward keeping.
    const Vec4 v = view_ * Vec4{center.x, center.y, center.z, 1};
    if (v.z - radius > 0.0f) {
        return false;
    }
    const float depth = -v.z + radius;
    const float half_h = depth / projection_(1, 1);
    const float half_w = depth / projection_(0, 0) + radius;
    const float y = v.y - half_h * projection_(2, 1);
    return std::abs(v.x) <= half_w && std::abs(y) <= half_h + radius;
}

void SceneRenderer::draw_triangle(std::span<const Vec3, 3> world, std::span<const Vec2, 3> uv,
                                  float shade, const Texture& texture, WrapMode wrap,
                                  bool cull_backfaces) {
    draw_lit_triangle(world, uv, {shade, shade, shade}, texture, wrap, cull_backfaces);
}

void SceneRenderer::draw_lit_triangle(std::span<const Vec3, 3> world, std::span<const Vec2, 3> uv,
                                      const std::array<float, 3>& shades, const Texture& texture,
                                      WrapMode wrap, bool cull_backfaces, float opacity) {
    // Clip in view space, where u and v are still linear, then project. Doing
    // it the other way round would interpolate texture coordinates across the
    // near plane incorrectly.
    std::array<ViewVertex, 3> view_space{};
    for (std::size_t k = 0; k < 3; ++k) {
        const Vec4 vp = view_ * Vec4{world[k].x, world[k].y, world[k].z, 1};
        const float shade = shades[k];
        view_space[k] = {vp.x, vp.y, vp.z, shade, shade, shade, uv[k].u, uv[k].v};
    }
    auto& clipped = clipped_;
    clipped.clear();
    clip_near(view_space.data(), /*near_z*/ -1.0f, clipped);

    for (std::size_t t = 0; t + 2 < clipped.size(); t += 3) {
        std::array<ScreenVertex, 3> screen{};
        bool ok = true;
        for (std::size_t k = 0; k < 3; ++k) {
            const ViewVertex& v = clipped[t + k];
            // `clipped` is already in view space, so only the projection may be
            // applied here; using the combined matrix would transform twice.
            if (!project(projection_, {v.x, v.y, v.z}, v.r, v.g, v.b, {v.u, v.v}, screen[k])) {
                ok = false;
                break;
            }
        }
        if (!ok) {
            continue;
        }
        // Preserve the mesh front faces under the reflected world view.
        if (cull_backfaces)
            std::swap(screen[1], screen[2]);
        if (texture.empty()) {
            framebuffer_.draw_triangle(screen[0], screen[1], screen[2], cull_backfaces);
        } else {
            framebuffer_.draw_triangle_textured(screen[0], screen[1], screen[2], texture, wrap,
                                                cull_backfaces, opacity);
        }
    }
}

void SceneRenderer::draw_billboard(Vec3 base, float width, float height, const Texture& texture,
                                   float shade, bool mirror, float opacity) {
    if (texture.empty() || width <= 0.0f || height <= 0.0f) {
        return;
    }
    const Vec3 half = billboard_right_ * (width * 0.5f);
    const Vec3 bl = base - half;
    const Vec3 br = base + half;
    const Vec3 tr{br.x, br.y + height, br.z};
    const Vec3 tl{bl.x, bl.y + height, bl.z};

    // Two triangles, with the texture spanning the quad exactly once.
    const float u0 = mirror ? 1.0f : 0.0f;
    const float u1 = mirror ? 0.0f : 1.0f;
    const std::array<Vec3, 3> first = {tl, bl, br};
    const std::array<Vec2, 3> first_uv = {Vec2{u0, 0}, Vec2{u0, 1}, Vec2{u1, 1}};
    draw_lit_triangle(first, first_uv, {shade, shade, shade}, texture, WrapMode::Clamp, false,
                      opacity);

    const std::array<Vec3, 3> second = {tl, br, tr};
    const std::array<Vec2, 3> second_uv = {Vec2{u0, 0}, Vec2{u1, 1}, Vec2{u1, 0}};
    draw_lit_triangle(second, second_uv, {shade, shade, shade}, texture, WrapMode::Clamp, false,
                      opacity);
}

bool write_ppm(const std::string& path, const Framebuffer& fb) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return false;
    }
    out << "P6\n" << fb.width() << " " << fb.height() << "\n255\n";
    const auto pixels = fb.color();
    const std::size_t count =
        static_cast<std::size_t>(fb.width()) * static_cast<std::size_t>(fb.height());
    for (std::size_t i = 0; i < count; ++i) {
        out.put(static_cast<char>(pixels[i * 4 + 0]));
        out.put(static_cast<char>(pixels[i * 4 + 1]));
        out.put(static_cast<char>(pixels[i * 4 + 2]));
    }
    return static_cast<bool>(out);
}

}  // namespace starhaven::render
