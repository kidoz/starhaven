#include <algorithm>
#include <functional>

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
// Sprite pixels are not world units and no table states the absolute scale, so
// these are calibrated by eye against the models. The frame table's per-sprite
// multiplier is applied on top (see docs/formats/dsft.md). `inferred`
constexpr float kDecorationScale = 1.0f;
constexpr float kActorScale = 1.2f;
constexpr float kObjectScale = 2.0f;

// The sky behind the world: the header's own texture where the map names
// one, and the day's rolled sky where it does not — the original's picker
// at 0x46df60 re-rolls once per game day, 80% from the nine fair skies
// {1,3,6,7,8,9,12,14,15}, 20% from the seven others {2,5,10,13,16,18,19},
// its own tables at 0x4c1874/0x4c1898, with "sky01" the fallback. Wrapped
// by azimuth and elevation and dimmed with the daylight; the
// projection is the engine's. `observed` for the roll and the tables.
void draw_sky(render::SceneRenderer& scene, assets::AssetCache& cache,
              const world::MapSession& session, float level, const std::string& rolled) {
    const std::string name =
        session.odm.header.sky_name.empty() ? rolled : session.odm.header.sky_name;
    const render::Texture& sky = cache.bitmap(name);
    if (sky.empty()) {
        return;
    }
    const auto pixels = scene.framebuffer().color();
    const auto view = scene.viewport();
    // Ray directions are affine in screen coordinates before normalization.
    // The sky fills only untouched depth, keeping its cost tied to visible sky.
    const auto origin = scene.ray(0, 0);
    const auto dx = scene.ray(1, 0) - origin;
    const auto dy = scene.ray(0, 1) - origin;
    for (int y = view.y; y < view.bottom(); ++y) {
        const auto row = origin + dy * (static_cast<float>(y) + 0.5f);
        for (int x = view.x; x < view.right(); ++x) {
            if (scene.framebuffer().depth_at(x, y) < 1.0f)
                continue;
            const auto uv = sky_uv(row + dx * (static_cast<float>(x) + 0.5f));
            const auto texel = sky.sample(uv.u, uv.v, render::WrapMode::Clamp);
            const auto di = static_cast<std::size_t>(y * scene.width() + x) * 4;
            // Fade into the same horizon color as distant scenery.
            const float haze = 0.46f * std::max(0.0f, 1.0f - std::abs(uv.v - 0.5f) * 9.0f);
            const auto sky_channel = [&](std::uint8_t channel, std::size_t offset) {
                const float light = static_cast<float>(channel) * level;
                return static_cast<std::uint8_t>(
                    light + haze * (static_cast<float>(pixels[di + offset]) - light));
            };
            pixels[di] = sky_channel(texel.r, 0);
            pixels[di + 1] = sky_channel(texel.g, 1);
            pixels[di + 2] = sky_channel(texel.b, 2);
        }
    }
}

void draw_outdoor(render::SceneRenderer& scene, const world::MapSession& session,
                  assets::AssetCache& cache, const render::Vec3& sun, float level,
                  std::uint32_t ticks) {
    const auto& mesh = session.terrain_mesh;
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        std::array<render::Vec3, 3> w{};
        std::array<render::Vec2, 3> uv{};
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t vi = mesh.indices[i + static_cast<std::size_t>(k)];
            w[static_cast<std::size_t>(k)] = mesh.vertices[vi];
            uv[static_cast<std::size_t>(k)] = mesh.uvs[vi];
        }
        std::array<float, 3> shade{};
        for (std::size_t k = 0; k < 3; ++k) {
            const auto& normal = mesh.normals[mesh.indices[i + k]];
            shade[k] = (std::clamp(render::dot(normal, sun), 0.0f, 1.0f) * 0.8f + 0.2f) * level;
        }
        // Both triangles use the common diagonal to pick a mip level.
        const auto tile = mesh.tile_ids[i / 3];
        const auto center = (w[1] + w[i % 6 == 0 ? 2 : 0]) * 0.5f;
        const auto span = scene.pixel_span(center, render::TerrainScale{}.cell_size);
        const auto& texture = session.tiles.texture_for(tile, span);
        scene.draw_lit_triangle(w, uv, shade, texture, render::WrapMode::Repeat, true);
        // Equal depth fails the depth test, so the water reaches only the
        // transparent texels of the edge. Reuse the live animated base.
        if (const auto base = session.shore_water[tile]) {
            const auto& water = session.tiles.texture_for(*base, span);
            if (!water.empty())
                scene.draw_lit_triangle(w, uv, shade, water, render::WrapMode::Repeat, true);
        }
    }

    // Backfaces are not culled: the MM6->renderer axis swap mirrors the space,
    // so on-disk winding no longer predicts screen winding, and the z-buffer
    // resolves the overdraw either way.
    for (const auto& m : session.meshes) {
        for (const auto& f : m.facets) {
            // The all-zero solid10 surface marks invisible event planes,
            // including the anti-flight trigger in New Sorpigal.
            if (f.vertex_count < 3 || f.texture_name == "solid10") {
                continue;
            }
            const render::Vec3 n = render::normalize(render::Vec3{f.nx(), f.nz(), f.ny()});
            const float lambert =
                (std::clamp(std::abs(render::dot(n, sun)), 0.0f, 1.0f) * 0.45f + 0.55f) * level;
            const render::Texture& tex = cache.bitmap(
                world::texture_frame_name(f.texture_name, session.texture_animations, ticks, true));
            const float inv_w = tex.width() > 0 ? 1.0f / static_cast<float>(tex.width()) : 0.0f;
            const float inv_h = tex.height() > 0 ? 1.0f / static_cast<float>(tex.height()) : 0.0f;
            for (std::size_t k = 1; k + 1 < f.vertex_count; ++k) {
                const std::size_t idx[3] = {0, k, k + 1};
                std::array<render::Vec3, 3> w{};
                std::array<render::Vec2, 3> uv{};
                for (int c = 0; c < 3; ++c) {
                    const auto& v = m.vertices[f.vertex_ids[idx[c]]];
                    w[static_cast<std::size_t>(c)] = world::to_render_space(v.x, v.y, v.z);
                    uv[static_cast<std::size_t>(c)] = {
                        static_cast<float>(f.texture_u(idx[c])) * inv_w,
                        static_cast<float>(f.texture_v(idx[c])) * inv_h};
                }
                scene.draw_triangle(w, uv, lambert, tex, render::WrapMode::Repeat, false);
            }
        }
    }
}

// Decorations, monsters and loot are all camera-facing billboards that pick
// their current picture out of the sprite frame table.
// `shown` is the animation each actor is currently in, which the fight
// changes: a monster flinches when hit and keeps its death picture after.
void draw_billboards(render::SceneRenderer& scene, const world::MapSession& session,
                     assets::AssetCache& cache, std::uint32_t ticks, const game::Mob& mob,
                     const render::Vec3& eye, const std::vector<std::string>& shown,
                     const std::vector<game::ActiveLaunch>& launches, const game::Battle* battle,
                     SpriteLighting lighting, std::span<const ActorPose> poses) {
    const auto draw = [&](const std::string& animation, const render::Vec3& position, float scale,
                          game::SpriteView view = {},
                          std::optional<std::uint32_t> animation_ticks = {}, bool luminous = false,
                          float opacity = 1.0f) {
        const game::SpriteChoice pick = game::choose_sprite(
            session.sprite_frames, animation, animation_ticks.value_or(ticks), view.index);
        if (pick.entry.empty() || pick.scale == 0) {
            return;
        }
        const render::Texture& tex = cache.sprite(pick.entry, pick.palette);
        if (tex.empty()) {
            return;
        }
        const float size = scale * pick.scale;
        const float height = static_cast<float>(tex.height()) * size;
        if (eye.y < position.y || eye.y > position.y + height)
            opacity = 1.0f;
        const auto center = position + render::Vec3{0, height * 0.5f, 0};
        const float width = static_cast<float>(tex.width()) * size;
        if (!scene.might_see(center, 0.5f * (width + height)))
            return;
        scene.draw_billboard(position, width, height, tex, luminous ? 1.0f : lighting.at(center),
                             view.mirror, opacity);
    };

    struct NearTree {
        const world::SessionDecoration* tree;
        float distance;
        float opacity;
    };
    std::vector<NearTree> near_trees;
    for (const auto& d : session.decorations) {
        if (!d.visible())
            continue;
        // A camera-facing trunk can fill the viewport even at the edge
        // of its collision cylinder. Leave quest targets fully visible.
        const auto* type = session.decoration_types.at(d.descriptor_id);
        if (type != nullptr && type->group == "tree" && d.event_id == 0 && !d.event_value) {
            const float distance = std::sqrt(game::flat_squared(eye, d.position));
            const auto radius = static_cast<float>(d.radius);
            if (distance < radius + 256) {
                const float opacity = std::max(0.0f, (distance - radius) / 256.0f);
                near_trees.push_back({&d, distance, opacity});
                continue;
            }
        }
        draw(session.decoration_animation(d), d.position, kDecorationScale);
    }
    // A monster is drawn from the side you are standing on: the view is the
    // angle between where it faces and where you are.
    for (std::size_t i = 0; i < session.actors.size(); ++i) {
        const auto& a = session.actors[i];
        const float to_eye = std::atan2(eye.z - a.position.z, eye.x - a.position.x);
        auto time = battle != nullptr ? battle->event_reaction_ticks(i) : std::nullopt;
        if (i < poses.size() && !time)
            time = poses[i].frame();
        draw(i >= shown.size() || shown[i].empty() ? a.animation : shown[i], a.position,
             kActorScale,
             game::sprite_view(i < poses.size() ? poses[i].facing(mob.facing(i)) : mob.facing(i),
                               to_eye),
             time);
    }
    for (const auto& o : session.objects) {
        const auto* descriptor = session.object_descriptors.at(o.descriptor_index);
        if (descriptor == nullptr ||
            descriptor->sprite_frame_index >= session.sprite_frames.size()) {
            continue;
        }
        const auto& frame = session.sprite_frames.frames()[descriptor->sprite_frame_index];
        if (frame.group_name.empty()) {
            continue;
        }
        draw(frame.group_name, o.position, kObjectScale);
    }
    // What a script launched, mid-flight.
    for (const auto& l : launches) {
        draw(l.animation, l.position, kObjectScale, {}, l.animation_ticks, true);
    }
    std::ranges::sort(near_trees, std::greater{}, &NearTree::distance);
    for (const auto& t : near_trees)
        draw(session.decoration_animation(*t.tree), t.tree->position, kDecorationScale, {}, {},
             false, t.opacity);
}

void draw_boxes(render::SceneRenderer& scene, const world::MapSession& session) {
    const render::Color box_color{255, 220, 0, 255};
    for (const auto& m : session.models) {
        std::array<render::ScreenVertex, 8> c{};
        const int corners[8][3] = {{m.min_x, m.min_y, m.min_z}, {m.max_x, m.min_y, m.min_z},
                                   {m.max_x, m.max_y, m.min_z}, {m.min_x, m.max_y, m.min_z},
                                   {m.min_x, m.min_y, m.max_z}, {m.max_x, m.min_y, m.max_z},
                                   {m.max_x, m.max_y, m.max_z}, {m.min_x, m.max_y, m.max_z}};
        bool ok = true;
        for (int k = 0; k < 8 && ok; ++k) {
            ok = scene.project_point(
                world::to_render_space(corners[k][0], corners[k][1], corners[k][2]),
                c[static_cast<std::size_t>(k)]);
        }
        if (!ok) {
            continue;
        }
        const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                                  {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
        for (const auto& e : edges) {
            scene.framebuffer().draw_line(c[static_cast<std::size_t>(e[0])],
                                          c[static_cast<std::size_t>(e[1])], box_color);
        }
    }
}

}  // namespace starhaven::presentation
