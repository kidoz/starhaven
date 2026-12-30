#include "campaign_route.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <ranges>
#include <set>
#include <stdexcept>
#include <vector>

#include "game/inspect.hpp"

namespace starhaven::campaign {
namespace {
using namespace game;
struct Node {
    render::Camera view;
    float fall;
    std::size_t previous;
    int depth;
};

bool aim(const GameSession& live, render::Camera& view, const Target& goal) {
    const auto delta = goal.at - view.position;
    if (render::length(delta) > kUseRange)
        return false;
    view.pitch = std::atan2(delta.y, std::hypot(delta.x, delta.z));
    if (std::abs(view.pitch) > render::Camera::kMaxPitch)
        return false;
    view.yaw = std::atan2(delta.x, -delta.z);
    const auto forward = view.forward();
    if (goal.actor != kNoActor) {
        return aimed_actor(live.session, live.battle, view.position, forward, kPartyReach) ==
               goal.actor;
    }
    const auto face = aimed_face(live.session, view.position, forward);
    const auto decor = aimed_decoration(live.session, view.position, forward);
    if (decor && (!face.found() || decor->distance < face.distance))
        return goal.event != 0 && !decor->global && decor->event == goal.event;
    return face.found() && face.event_id == goal.event;
}
// Weighted best-first search samples eight headings. A finite search
// failure is a route diagnostic, never permission to reposition the party.
bool attempt(GameSession& live, std::span<const Target> targets, int& steps,
             const data::MonsterStatsTable& monsters, const data::SpellStatsTable& spells) {
    if (live.turn_based || live.pending_round || targets.empty())
        throw std::runtime_error("walking needs real time and a target");
    const int ticks = live.session.outdoor() ? 10 : 4;
    constexpr MoveInput kInput{.forward = true, .speed = 1200.f, .dt = FixedSteps::kStep};
    const float stride = static_cast<float>(ticks) * kInput.speed * kInput.dt;
    using Candidate = std::pair<float, std::size_t>;
    std::priority_queue<Candidate, std::vector<Candidate>, std::greater<>> frontier;
    std::vector<Node> nodes{{live.camera, live.fall_speed, 0, 0}};
    frontier.emplace(0, 0);
    std::set<std::array<long, 3>> visited;
    float nearest = 1e9f;
    while (!frontier.empty() && visited.size() < 16000) {
        const auto index = frontier.top().second;
        frontier.pop();
        const auto current = nodes[index];
        const auto pos = current.view.position;
        const float cell = stride * 0.7f;
        if (!visited
                 .insert({
                     std::lround(pos.x / cell),
                     std::lround(pos.y / 64.f),
                     std::lround(pos.z / cell),
                 })
                 .second)
            continue;
        for (const auto& target : targets) {
            auto view = current.view;
            if (!aim(live, view, target))
                continue;
            std::vector<float> path;
            for (auto i = index; i != 0; i = nodes[i].previous)
                path.push_back(nodes[i].view.yaw);
            for (const float yaw : std::views::reverse(path)) {
                live.camera.pitch = 0;
                live.camera.yaw = yaw;
                for (int i = 0; i < ticks; ++i) {
                    (void)live.advance(kInput, false, monsters, spells);
                    ++steps;
                    if (std::ranges::none_of(live.party,
                                             [](const auto& member) { return member.can_act(); }))
                        throw std::runtime_error("party incapacitated on approach in " +
                                                 live.session.file_name);
                }
                if (target.actor != kNoActor &&
                    render::length(live.session.actors.at(target.actor).position -
                                   live.camera.position) < kPartyReach)
                    break;
            }
            auto now = target;
            if (target.actor != kNoActor) {
                const auto& actor = live.session.actors.at(target.actor);
                now.at = actor.position;
                now.at.y += actor_body(live.session, actor).height * 0.5f;
            }
            return aim(live, live.camera, now);
        }
        for (int i = 0; i < 8; ++i) {
            Node next{current.view, current.fall, index, current.depth + 1};
            next.view.yaw = static_cast<float>(i) * render::kPi / 4;
            next.view.pitch = 0;
            for (int j = 0; j < ticks; ++j)
                live.step_camera(next.view, next.fall, kInput, false);
            if (next.view.position.y < -32768.f)
                continue;
            float distance = 1e9f;
            for (const auto& target : targets)
                distance = std::min(distance, render::length(next.view.position - target.at));
            nearest = std::min(nearest, distance);
            frontier.emplace(static_cast<float>(next.depth) * stride + distance * 2.f,
                             nodes.size());
            nodes.push_back(next);
        }
    }
    throw std::runtime_error(live.session.file_name + " no path to event " +
                             std::to_string(targets.front().event) + ", nearest " +
                             std::to_string(nearest) + " units");
}
}  // namespace

int approach(game::GameSession& live, std::span<const Target> targets,
             const data::MonsterStatsTable& monsters, const data::SpellStatsTable& spells) {
    std::vector<Target> goals(targets.begin(), targets.end());
    int steps = 0;
    for (int i = 0; i < 8; ++i) {
        for (auto& goal : goals) {
            if (goal.actor != game::kNoActor) {
                const auto& actor = live.session.actors.at(goal.actor);
                goal.at = actor.position;
                goal.at.y += game::actor_body(live.session, actor).height * 0.5f;
            }
        }
        if (attempt(live, goals, steps, monsters, spells))
            return steps;
    }
    throw std::runtime_error("movement replay diverged in " + live.session.file_name);
}
}  // namespace starhaven::campaign
