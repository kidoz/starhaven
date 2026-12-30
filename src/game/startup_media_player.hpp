#ifndef STARHAVEN_GAME_STARTUP_MEDIA_PLAYER_HPP
#define STARHAVEN_GAME_STARTUP_MEDIA_PLAYER_HPP

struct SDL_Renderer;

namespace starhaven::assets {
class AssetCache;
}

namespace starhaven::game {

// Use the application's logical 640x480 renderer before world construction.
// False means the player closed the window during the opening.
[[nodiscard]] bool play_opening_media(assets::AssetCache& cache, SDL_Renderer* renderer);

}  // namespace starhaven::game

#endif  // STARHAVEN_GAME_STARTUP_MEDIA_PLAYER_HPP
