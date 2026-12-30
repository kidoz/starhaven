#include "core/render/rasterizer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace starhaven::render {

void Framebuffer::quantize_rgb565() {
    for (std::size_t i = 0; i < color_.size(); i += 4) {
        const unsigned r = color_[i];
        const unsigned g = color_[i + 1];
        const unsigned b = color_[i + 2];
        color_[i] = static_cast<std::uint8_t>((r & 248U) | (r >> 5));
        color_[i + 1] = static_cast<std::uint8_t>((g & 252U) | (g >> 6));
        color_[i + 2] = static_cast<std::uint8_t>((b & 248U) | (b >> 5));
    }
}

void Framebuffer::clear(Color c) {
    for (int i = 0, n = width_ * height_; i < n; ++i) {
        color_[i * 4 + 0] = c.r;
        color_[i * 4 + 1] = c.g;
        color_[i * 4 + 2] = c.b;
        color_[i * 4 + 3] = c.a;
    }
}

void Framebuffer::clear_depth(float z) {
    std::fill(depth_.begin(), depth_.end(), z);
}

namespace {

// Edge function: positive if p is to the left of a->b (CCW). Used for both the
// fill test and backface winding.
inline float edge(float ax, float ay, float bx, float by, float px, float py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

}  // namespace

void Framebuffer::draw_triangle(const ScreenVertex& v0, const ScreenVertex& second,
                                const ScreenVertex& third, bool cull_backfaces) {
    const float signed_area = edge(v0.x, v0.y, second.x, second.y, third.x, third.y);
    if (signed_area == 0.0f || (cull_backfaces && signed_area < 0))
        return;
    const auto& v1 = signed_area < 0 ? third : second;
    const auto& v2 = signed_area < 0 ? second : third;
    const float area = std::abs(signed_area);

    // Bounding box clipped to the screen.
    const float minx = std::max(static_cast<float>(view_.x), std::min({v0.x, v1.x, v2.x}));
    const float maxx = std::min(static_cast<float>(view_.right()), std::max({v0.x, v1.x, v2.x}));
    const float miny = std::max(static_cast<float>(view_.y), std::min({v0.y, v1.y, v2.y}));
    const float maxy = std::min(static_cast<float>(view_.bottom()), std::max({v0.y, v1.y, v2.y}));
    if (maxx < minx || maxy < miny) {
        return;
    }

    const float inv_area = 1.0f / area;
    const int x0 = static_cast<int>(std::floor(minx));
    const int x1 = std::min(view_.right() - 1, static_cast<int>(std::floor(maxx)));
    const int y0 = static_cast<int>(std::floor(miny));
    const int y1 = std::min(view_.bottom() - 1, static_cast<int>(std::floor(maxy)));

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            const float e0 = edge(v1.x, v1.y, v2.x, v2.y, px, py);
            const float e1 = edge(v2.x, v2.y, v0.x, v0.y, px, py);
            const float e2 = edge(v0.x, v0.y, v1.x, v1.y, px, py);
            if (e0 < 0 || e1 < 0 || e2 < 0)
                continue;
            // Barycentric weights (proportional to edge functions).
            const float w0 = e0 * inv_area;
            const float w1 = e1 * inv_area;
            const float w2 = e2 * inv_area;
            const float z = w0 * v0.z + w1 * v1.z + w2 * v2.z;
            const int idx = y * width_ + x;
            if (z >= 0.0f && z <= 1.0f && z < depth_[idx]) {
                const float a0 = w0 * v0.inv_w;
                const float a1 = w1 * v1.inv_w;
                const float a2 = w2 * v2.inv_w;
                const float total = a0 + a1 + a2;
                if (total == 0)
                    continue;
                depth_[idx] = z;
                const float r = (a0 * v0.r + a1 * v1.r + a2 * v2.r) / total;
                const float g = (a0 * v0.g + a1 * v1.g + a2 * v2.g) / total;
                const float b = (a0 * v0.b + a1 * v1.b + a2 * v2.b) / total;
                color_[idx * 4 + 0] = static_cast<std::uint8_t>(std::clamp(r, 0.0f, 1.0f) * 255.0f);
                color_[idx * 4 + 1] = static_cast<std::uint8_t>(std::clamp(g, 0.0f, 1.0f) * 255.0f);
                color_[idx * 4 + 2] = static_cast<std::uint8_t>(std::clamp(b, 0.0f, 1.0f) * 255.0f);
                color_[idx * 4 + 3] = 255;
            }
        }
    }
}

void Framebuffer::draw_triangle_textured(const ScreenVertex& a, const ScreenVertex& b,
                                         const ScreenVertex& c, const Texture& texture,
                                         WrapMode wrap, bool cull_backfaces, float opacity) {
    if (texture.empty() || !(opacity > 0.0f))
        return;
    if (opacity < 1.0f)
        textured<true>(a, b, c, texture, wrap, cull_backfaces, opacity);
    else
        textured<false>(a, b, c, texture, wrap, cull_backfaces, 1.0f);
}

template <bool Blend>
void Framebuffer::textured(const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c,
                           const Texture& texture, WrapMode wrap, bool cull_backfaces,
                           float opacity) {
    float area = edge(a.x, a.y, b.x, b.y, c.x, c.y);
    if (area == 0.0f) {
        return;  // degenerate
    }

    // The coverage test below assumes positive (CCW) winding. Rather than test
    // both signs per pixel, normalize the winding once by swapping two
    // vertices; a clockwise triangle then rasterizes identically.
    const ScreenVertex* pv0 = &a;
    const ScreenVertex* pv1 = &b;
    const ScreenVertex* pv2 = &c;
    if (area < 0.0f) {
        if (cull_backfaces) {
            return;  // back face
        }
        std::swap(pv1, pv2);
        area = -area;
    }
    const ScreenVertex& v0 = *pv0;
    const ScreenVertex& v1 = *pv1;
    const ScreenVertex& v2 = *pv2;

    const float minx = std::max(static_cast<float>(view_.x), std::min({v0.x, v1.x, v2.x}));
    const float maxx = std::min(static_cast<float>(view_.right()), std::max({v0.x, v1.x, v2.x}));
    const float miny = std::max(static_cast<float>(view_.y), std::min({v0.y, v1.y, v2.y}));
    const float maxy = std::min(static_cast<float>(view_.bottom()), std::max({v0.y, v1.y, v2.y}));
    if (maxx < minx || maxy < miny) {
        return;
    }

    const float inv_area = 1.0f / area;
    const int x0 = static_cast<int>(std::floor(minx));
    const int x1 = std::min(view_.right() - 1, static_cast<int>(std::floor(maxx)));
    const int y0 = static_cast<int>(std::floor(miny));
    const int y1 = std::min(view_.bottom() - 1, static_cast<int>(std::floor(maxy)));

    // Perspective-correct interpolation works on u/w, v/w and 1/w, all of
    // which vary linearly in screen space. Precompute the per-vertex numerators
    // once rather than per pixel.
    const float uw0 = v0.u * v0.inv_w;
    const float uw1 = v1.u * v1.inv_w;
    const float uw2 = v2.u * v2.inv_w;
    const float vw0 = v0.v * v0.inv_w;
    const float vw1 = v1.v * v1.inv_w;
    const float vw2 = v2.v * v2.inv_w;
    const Vec3 rgb0 = Vec3{v0.r, v0.g, v0.b} * v0.inv_w;
    const Vec3 rgb1 = Vec3{v1.r, v1.g, v1.b} * v1.inv_w;
    const Vec3 rgb2 = Vec3{v2.r, v2.g, v2.b} * v2.inv_w;

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            // The two halves of a fading quad must agree on their shared
            // edge. Evaluate it in one order and assign ties to one side.
            const auto coverage = [px, py](const ScreenVertex& u, const ScreenVertex& v) {
                if constexpr (Blend) {
                    if (u.y > v.y || (u.y == v.y && u.x > v.x)) {
                        const float e = -edge(v.x, v.y, u.x, u.y, px, py);
                        return e == 0 ? -1.0f : e;
                    }
                }
                return edge(u.x, u.y, v.x, v.y, px, py);
            };
            const float e0 = coverage(v1, v2);
            const float e1 = coverage(v2, v0);
            const float e2 = coverage(v0, v1);
            if (e0 < 0 || e1 < 0 || e2 < 0)
                continue;

            const float w0 = e0 * inv_area;
            const float w1 = e1 * inv_area;
            const float w2 = e2 * inv_area;

            const float z = w0 * v0.z + w1 * v1.z + w2 * v2.z;
            const int idx = y * width_ + x;
            if (z < 0.0f || z > 1.0f || z >= depth_[idx]) {
                continue;
            }

            // Recover the true u,v by dividing the interpolated u/w by the
            // interpolated 1/w. This is what keeps a grazing-angle ground
            // plane from swimming.
            const float inv_w = w0 * v0.inv_w + w1 * v1.inv_w + w2 * v2.inv_w;
            if (inv_w == 0.0f) {
                continue;  // degenerate projection; nothing sensible to sample
            }
            const float w_recip = 1.0f / inv_w;
            const float u = (w0 * uw0 + w1 * uw1 + w2 * uw2) * w_recip;
            const float v = (w0 * vw0 + w1 * vw1 + w2 * vw2) * w_recip;

            const Color texel = texture.sample(u, v, wrap);
            if (texel.a == 0) {
                // Alpha-tested cutout: contributes neither color nor depth, so
                // geometry behind it still draws.
                continue;
            }

            // Interpolate lighting in the same space as the texture.
            const auto rgb = (rgb0 * w0 + rgb1 * w1 + rgb2 * w2) * w_recip;
            // Partially faded sprites are submitted back to front after
            // opaque geometry. Keep the depth test for foreground objects.
            const auto channel = [=](std::uint8_t src, float shade, std::uint8_t dst) {
                const float lit = std::clamp(static_cast<float>(src) * shade, 0.0f, 255.0f);
                if constexpr (Blend) {
                    const auto background = static_cast<float>(dst);
                    return static_cast<std::uint8_t>(background + (lit - background) * opacity);
                }
                return static_cast<std::uint8_t>(lit);
            };
            depth_[idx] = z;
            const auto offset = static_cast<std::size_t>(idx) * 4;
            color_[offset] = channel(texel.r, rgb.x, color_[offset]);
            color_[offset + 1] = channel(texel.g, rgb.y, color_[offset + 1]);
            color_[offset + 2] = channel(texel.b, rgb.z, color_[offset + 2]);
            color_[offset + 3] = texel.a;
        }
    }
}

void Framebuffer::draw_line(const ScreenVertex& a, const ScreenVertex& b, Color color) {
    // Bresenham, z-tested against the existing depth so the line is occluded
    // by nearer terrain. We interpolate z linearly across the line.
    int x0 = static_cast<int>(std::round(a.x));
    int y0 = static_cast<int>(std::round(a.y));
    int x1 = static_cast<int>(std::round(b.x));
    int y1 = static_cast<int>(std::round(b.y));
    const int dx = std::abs(x1 - x0);
    const int dy = std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    const int steps = std::max({dx, dy, 1});
    const float inv_steps = 1.0f / static_cast<float>(steps);

    int safety = 0;
    for (int i = 0;; ++i) {
        if (view_.contains(x0, y0)) {
            const float t = static_cast<float>(i) * inv_steps;
            const float z = a.z + (b.z - a.z) * t;
            const int idx = y0 * width_ + x0;
            // Draw the line on top of geometry (z <= stored), ignoring the
            // depth test so debug boxes remain visible even behind hills.
            (void)z;
            (void)idx;
            color_[idx * 4 + 0] = color.r;
            color_[idx * 4 + 1] = color.g;
            color_[idx * 4 + 2] = color.b;
            color_[idx * 4 + 3] = 255;
        }
        if (x0 == x1 && y0 == y1)
            break;
        if (++safety > 10000)
            break;  // guard against malformed input
        const int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void Framebuffer::draw_point(const ScreenVertex& p, Color color) {
    const int cx = static_cast<int>(std::round(p.x));
    const int cy = static_cast<int>(std::round(p.y));
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int x = cx + dx;
            const int y = cy + dy;
            if (!view_.contains(x, y))
                continue;
            const int idx = (y * width_ + x) * 4;
            color_[idx + 0] = color.r;
            color_[idx + 1] = color.g;
            color_[idx + 2] = color.b;
            color_[idx + 3] = 255;
        }
    }
}

// --- Near-plane clipping ---------------------------------------------------

namespace {

void emit_tri(std::vector<ViewVertex>& out, ViewVertex a, ViewVertex b, ViewVertex c) {
    out.push_back(a);
    out.push_back(b);
    out.push_back(c);
}

// Linear interpolation between two view vertices at param t in [0,1].
//
// u and v are interpolated here too. That is exact because clipping runs in
// view space, before the projective divide, where texture coordinates are
// still a linear function of position.
ViewVertex lerp(const ViewVertex& a, const ViewVertex& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
            a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t,
            a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t};
}

}  // namespace

void clip_near(const ViewVertex in[3], float near_z, std::vector<ViewVertex>& out) {
    // near_z is the view-space z of the near plane (a negative value, e.g. -1).
    // A vertex is "in" if z <= near_z (farther than near, i.e. in front).
    // (View space: camera at origin looking down -Z, so visible z is negative
    // and more-negative = farther.)
    auto in_front = [near_z](const ViewVertex& v) { return v.z <= near_z; };

    const bool a_in = in_front(in[0]);
    const bool b_in = in_front(in[1]);
    const bool c_in = in_front(in[2]);
    const int count = int(a_in) + int(b_in) + int(c_in);
    if (count == 0) {
        return;  // fully clipped
    }
    if (count == 3) {
        emit_tri(out, in[0], in[1], in[2]);
        return;
    }

    // Intersection param between two vertices crossing the plane.
    auto cross_t = [near_z](const ViewVertex& p, const ViewVertex& q) {
        // solve p.z + t*(q.z - p.z) = near_z
        return (near_z - p.z) / (q.z - p.z);
    };

    if (count == 1) {
        // One in, two out -> one smaller triangle.
        const ViewVertex* keep = a_in ? &in[0] : (b_in ? &in[1] : &in[2]);
        const ViewVertex* n1 = a_in ? &in[1] : (b_in ? &in[2] : &in[0]);
        const ViewVertex* n2 = a_in ? &in[2] : (b_in ? &in[0] : &in[1]);
        const float t1 = cross_t(*keep, *n1);
        const float t2 = cross_t(*keep, *n2);
        emit_tri(out, *keep, lerp(*keep, *n1, t1), lerp(*keep, *n2, t2));
        return;
    }

    // count == 2: two in, one out -> a quad (two triangles).
    // Take both surviving vertices in cyclic order for every permutation.
    int outside = 0;
    if (!b_in)
        outside = 1;
    if (!c_in)
        outside = 2;
    const ViewVertex* out_v = &in[outside];
    const ViewVertex* i1 = &in[(outside + 1) % 3];
    const ViewVertex* i2 = &in[(outside + 2) % 3];
    const float t1 = cross_t(*i1, *out_v);
    const float t2 = cross_t(*i2, *out_v);
    const ViewVertex p1 = lerp(*i1, *out_v, t1);
    const ViewVertex p2 = lerp(*i2, *out_v, t2);
    emit_tri(out, *i1, p2, p1);
    emit_tri(out, *i1, *i2, p2);
}

}  // namespace starhaven::render
