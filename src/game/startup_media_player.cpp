#include "game/startup_media_player.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "core/assets/asset_cache.hpp"
#include "game/ambient_mixer.hpp"
#include "game/startup_flow.hpp"
#include "game/startup_media.hpp"

namespace starhaven::game {

namespace {

constexpr std::uint64_t kWarningMilliseconds = 1400;

[[nodiscard]] std::string warning_for(const StartupMediaReport& report) {
    if (report.outcome == StartupMediaOutcome::Unavailable) {
        return report.reel + " is unavailable; continuing.";
    }
    return report.reel + " could not be decoded; continuing.";
}

void destroy_picture(SDL_Texture*& picture) {
    if (picture != nullptr) {
        SDL_DestroyTexture(picture);
        picture = nullptr;
    }
}

}  // namespace

bool play_opening_media(assets::AssetCache& cache, SDL_Renderer* renderer) {
    StartupFlow flow;
    (void)flow.dispatch(StartupAction::ResourcesReady);
    StartupMediaController media;
    AmbientMixer audio;
    SDL_Texture* picture = nullptr;
    ReelClock clock;
    std::uint64_t warning_until = 0;
    std::string warning;
    bool quit = false;

    const auto finish_report = [&](const StartupMediaReport& report,
                                   std::optional<StartupAction> override_action = std::nullopt) {
        std::cout << "opening " << report.reel << ": " << startup_media_outcome_name(report.outcome)
                  << " (" << clock.frames() << " frames in " << clock.elapsed(SDL_GetTicks())
                  << " ms)\n";
        audio.stop_room();
        destroy_picture(picture);
        clock = {};
        (void)flow.dispatch(
            override_action.value_or(startup_action_for_media_outcome(report.outcome)));
        if ((report.outcome == StartupMediaOutcome::Unavailable && report.reel != "jvc") ||
            report.outcome == StartupMediaOutcome::DecodeFailed) {
            warning = warning_for(report);
            warning_until = SDL_GetTicks() + kWarningMilliseconds;
        }
    };

    while (!quit && (flow.media_active() || SDL_GetTicks() < warning_until)) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                quit = true;
                break;
            }
            if (media.active() && ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) ||
                                   event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)) {
                const bool escape =
                    event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE;
                if (const auto report = media.skip()) {
                    finish_report(
                        *report,
                        escape ? std::optional<StartupAction>{StartupAction::MediaEscapeSkipped}
                               : std::nullopt);
                }
            }
        }
        if (quit) {
            break;
        }

        const std::uint64_t now = SDL_GetTicks();
        if (now >= warning_until && flow.media_active()) {
            if (!media.active()) {
                const std::string reel{flow.movie_name()};
                std::vector<std::byte> bytes;
                (void)cache.interior_bytes(reel, bytes);
                if (const auto report = media.begin(reel, bytes)) {
                    finish_report(*report);
                }
            }
            if (media.active() && clock.due(now)) {
                StartupMediaFrame frame;
                if (const auto report = media.advance(frame)) {
                    finish_report(*report);
                } else if (!frame.rgba.empty()) {
                    if (picture == nullptr) {
                        picture = SDL_CreateTexture(
                            renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING,
                            static_cast<int>(frame.width), static_cast<int>(frame.height));
                        if (picture != nullptr)
                            SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
                    }
                    if (picture == nullptr ||
                        !SDL_UpdateTexture(picture, nullptr, frame.rgba.data(),
                                           static_cast<int>(frame.width * 4))) {
                        const StartupMediaReport failed{
                            StartupMediaOutcome::DecodeFailed,
                            std::string(media.reel()),
                        };
                        media.release();
                        finish_report(failed);
                    } else {
                        if (!frame.audio.empty()) {
                            audio.play_room_chunk(frame.audio.data(), frame.audio.size(),
                                                  static_cast<int>(frame.audio_rate),
                                                  frame.audio_channels == 2);
                        }
                        clock.presented(SDL_GetTicks(), frame.fps);
                    }
                }
            }
        }

        // Preserve the last presented surface until the next reel or title is ready.
        if (picture == nullptr && SDL_GetTicks() >= warning_until)
            continue;
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        if (picture != nullptr) {
            // The intro is encoded at half resolution. Present all opening
            // reels on the same logical canvas, preserving their 4:3 aspect.
            SDL_RenderTexture(renderer, picture, nullptr, nullptr);
        }
        if (SDL_GetTicks() < warning_until) {
            SDL_SetRenderScale(renderer, 2.0f, 2.0f);
            SDL_SetRenderDrawColor(renderer, 238, 190, 126, 255);
            SDL_RenderDebugText(renderer, 20.0f, 110.0f, warning.c_str());
            SDL_SetRenderDrawColor(renderer, 210, 210, 205, 255);
            SDL_RenderDebugText(renderer, 20.0f, 126.0f,
                                "Startup will continue without this optional reel.");
            SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        }
        SDL_RenderPresent(renderer);
        SDL_Delay(8);
    }

    media.release();
    audio.stop();
    destroy_picture(picture);
    return !quit;
}

}  // namespace starhaven::game
