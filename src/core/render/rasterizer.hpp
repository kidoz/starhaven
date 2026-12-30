#ifndef STARHAVEN_CORE_RENDER_RASTERIZER_HPP
#define STARHAVEN_CORE_RENDER_RASTERIZER_HPP

#include <cstdint>
#include <span>
#include <vector>

#include "core/render/color.hpp"
#include "core/render/math3d.hpp"
#include "core/render/texture.hpp"

namespace starhaven::render {

// A renderable vertex after transform: screen-space x,y plus NDC z in [0,1]
// and an interpolated color channel (linear RGB 0..1, premultiplied by shading).
struct ScreenVertex {
    float x = 0;                // pixel x (may be off-screen)
    float y = 0;                // pixel y
    float z = 0;                // NDC depth in [0,1] (0 = near, 1 = far)
    float r = 1, g = 1, b = 1;  // linear RGB 0..1 (e.g. shaded surface color)

    // Texture coordinates, and the reciprocal of the clip-space w this vertex
    // was projected by. Perspective-correct interpolation needs 1/w, which the
    // projection step already computes and would otherwise discard; see
    // draw_triangle_textured. inv_w defaults to 1 so that vertices built for
    // the untextured path (and orthographic/2D use) interpolate affinely.
    float u = 0, v = 0;
    float inv_w = 1;
};

// World drawing is clipped to this half-open rectangle. HUD blits use
// the whole color buffer, including the space outside the world.
struct Viewport {
    int x;
    int y;
    int width;
    int height;
    [[nodiscard]] constexpr int right() const { return x + width; }
    [[nodiscard]] constexpr int bottom() const { return y + height; }
    [[nodiscard]] constexpr int center_x() const { return x + width / 2; }
    [[nodiscard]] constexpr int center_y() const { return y + height / 2; }
    [[nodiscard]] constexpr bool contains(int px, int py) const {
        return px >= x && px < right() && py >= y && py < bottom();
    }
    [[nodiscard]] constexpr bool fits(int w, int h) const {
        return x >= 0 && y >= 0 && width > 0 && height > 0 && width <= w && height <= h &&
               x <= w - width && y <= h - height;
    }
};

// A w×h framebuffer with an RGBA color buffer and a [0,1] z-buffer. y grows
// downward (row 0 at the top of the screen).
class Framebuffer {
public:
    Framebuffer(int width, int height, Viewport view = {})
        : width_(width), height_(height),
          view_(view.fits(width, height) ? view : Viewport{0, 0, width, height}),
          color_(static_cast<std::size_t>(width) * height * 4, 0),
          depth_(static_cast<std::size_t>(width) * height, 1.0f) {}

    [[nodiscard]] Viewport viewport() const { return view_; }
    int width() const { return width_; }
    int height() const { return height_; }
    std::span<std::uint8_t> color() { return color_; }
    std::span<const std::uint8_t> color() const { return color_; }

    // Present the original 5/6/5 color precision after compositing.
    // Replicate the high bits when expanding to SDL's eight-bit channels.
    void quantize_rgb565();

    // The z-buffer, so an overlay can tell whether the world already drew
    // something nearer than the point it is about to annotate. Values are the
    // same [0,1] NDC depth `project_point` reports; 1 is the cleared far
    // plane, so nothing was drawn there.
    [[nodiscard]] std::span<const float> depth() const { return depth_; }

    // The depth already written at a pixel, or 1 when the pixel is outside.
    [[nodiscard]] float depth_at(int x, int y) const {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) {
            return 1.0f;
        }
        return depth_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                      static_cast<std::size_t>(x)];
    }

    void clear(Color c);
    void clear_depth(float z = 1.0f);

    // Rasterize a filled, z-buffered triangle. Vertices may be in any order.
    // Backface culling is optional (pass true to skip CCW-back faces, where
    // "back" is determined by screen-space winding).
    void draw_triangle(const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c,
                       bool cull_backfaces);

    // Rasterize a filled, z-buffered, textured triangle.
    //
    // Interpolation is perspective-correct: u/w, v/w and 1/w are interpolated
    // linearly in screen space and divided per pixel, so a ground plane viewed
    // at a grazing angle does not show the characteristic affine "swim" that
    // the original software renderers exhibited between subdivisions.
    //
    // The sampled texel is modulated by the interpolated vertex color, so the
    // existing Lambertian terrain shading composes with a texture unchanged.
    // A texel with alpha 0 is skipped entirely (no color, no depth write),
    // which is what MM6's alpha-tested foliage and fence sprites require.
    //
    // Drawing with an empty texture is a no-op rather than an error; callers
    // resolving textures from archives may legitimately not have one yet.
    void draw_triangle_textured(const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c,
                                const Texture& texture, WrapMode wrap, bool cull_backfaces,
                                float opacity = 1.0f);

    // Draw a z-tested line (wireframe) in the given color. Used for debugging
    // overlays such as model bounding boxes.
    void draw_line(const ScreenVertex& a, const ScreenVertex& b, Color color);

    // Plot a single point (a small 3x3 block) in the given color. Used for
    // debug overlays such as model vertex clouds.
    void draw_point(const ScreenVertex& p, Color color);

private:
    template <bool Blend>
    void textured(const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c,
                  const Texture& texture, WrapMode wrap, bool cull_backfaces, float opacity);

    int width_;
    int height_;
    Viewport view_;
    std::vector<std::uint8_t> color_;
    std::vector<float> depth_;
};

// Clip a triangle (in view space, pre-projection) against the near plane
// z = -near. Emits 0, 1, or 2 triangles. Each view vertex carries
// (x,y,z,r,g,b,u,v). This keeps the rasterizer from dividing by w<=0 for
// geometry behind/through the camera.
//
// Clipping happens before the projective divide, where u and v are still
// linear in view space. Interpolating them here is therefore exact, and the
// perspective correction applied later in draw_triangle_textured stays valid
// for the vertices this introduces.
struct ViewVertex {
    float x = 0, y = 0, z = 0;
    float r = 1, g = 1, b = 1;
    float u = 0, v = 0;
};
void clip_near(const ViewVertex in[3], float near_z, std::vector<ViewVertex>& out_tris);

}  // namespace starhaven::render

#endif  // STARHAVEN_CORE_RENDER_RASTERIZER_HPP
