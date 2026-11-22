#ifndef STARHAVEN_GAME_WEATHER_HPP
#define STARHAVEN_GAME_WEATHER_HPP

namespace starhaven::game {

// Left and Right shove the weather field while opcode 10's gate is clear.
// The original adds the same delta to the X of each of its particles and
// wraps that coordinate. StarHaven keeps the one shared drift the gate
// controls. A set gate leaves the drift unchanged.
inline void nudge_weather(int& drift, bool left, bool right, bool gate_set) noexcept {
    if (gate_set) {
        return;
    }
    if (left) {
        drift += 10;
    }
    if (right) {
        drift -= 10;
    }
}

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_WEATHER_HPP
