#ifndef STARHAVEN_GAME_SIMULATION_HPP
#define STARHAVEN_GAME_SIMULATION_HPP

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "game/player.hpp"

namespace starhaven::game {

// Accumulate sixtieths of a nanosecond to avoid truncating the tick period.
// After a debugger stop or window drag, catch up by at most 250 ms.
class FixedSteps {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr int kFrequency = 60;
    static constexpr float kStep = 1.0f / kFrequency;

    void reset() noexcept {
        active_ = false;
        remainder_ = 0;
    }

    [[nodiscard]] int advance(Clock::time_point now, bool active, bool deterministic) noexcept {
        if (!active) {
            reset();
            return 0;
        }
        if (deterministic) {
            reset();
            return 1;
        }
        const auto elapsed = active_ ? now - previous_ : Clock::duration::zero();
        previous_ = now;
        active_ = true;
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        remainder_ += std::clamp<std::int64_t>(ns, 0, 250000000) * kFrequency;
        const int steps = static_cast<int>(remainder_ / 1000000000);
        remainder_ %= 1000000000;
        return steps;
    }

private:
    Clock::time_point previous_;
    std::int64_t remainder_ = 0;
    bool active_ = false;
};

struct SimulationResult {
    float elapsed = 0;
    std::string message;
    std::vector<std::uint32_t> sounds;
};
}  // namespace starhaven::game
#endif
