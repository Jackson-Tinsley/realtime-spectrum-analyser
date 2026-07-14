// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "display/sdl_spectrum_view.hpp"

#include <array>
#include <stdexcept>

namespace spectrum {
namespace {

std::runtime_error sdl_error(const std::string& operation) {
    return std::runtime_error{operation + ": " + SDL_GetError()};
}

}  // namespace

SdlSpectrumView::SdlSpectrumView(const int width, const int height,
                                 const bool hidden) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw sdl_error("could not initialize SDL video");
    }
    const auto flags = SDL_WINDOW_RESIZABLE |
                       (hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_HIGH_PIXEL_DENSITY);
    window_ = SDL_CreateWindow("Realtime Spectrum Analyser", width, height, flags);
    if (window_ == nullptr) {
        SDL_Quit();
        throw sdl_error("could not create spectrum window");
    }
    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (renderer_ == nullptr) {
        SDL_DestroyWindow(window_);
        SDL_Quit();
        throw sdl_error("could not create spectrum renderer");
    }
}

SdlSpectrumView::~SdlSpectrumView() {
    SDL_DestroyRenderer(renderer_);
    SDL_DestroyWindow(window_);
    SDL_Quit();
}

bool SdlSpectrumView::poll() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT ||
            event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            return false;
        }
    }
    return true;
}

std::optional<std::string> SdlSpectrumView::render(
    const SpectrumFrame* frame, const Diagnostics&) {
    if (frame != nullptr) {
        last_frame_ = *frame;
    }

    int width = 0;
    int height = 0;
    if (!SDL_GetRenderOutputSize(renderer_, &width, &height)) {
        return "could not query renderer size: " + std::string{SDL_GetError()};
    }
    if (!SDL_SetRenderDrawColor(renderer_, 15, 18, 24, 255) ||
        !SDL_RenderClear(renderer_)) {
        return "could not clear renderer: " + std::string{SDL_GetError()};
    }

    if (!SDL_SetRenderDrawColor(renderer_, 48, 54, 66, 255)) {
        return "could not set grid color: " + std::string{SDL_GetError()};
    }
    constexpr std::array<float, 4> grid_fractions{0.25F, 0.5F, 0.75F, 1.0F};
    for (const auto fraction : grid_fractions) {
        const auto y = fraction * static_cast<float>(height - 1);
        if (!SDL_RenderLine(renderer_, 0.0F, y, static_cast<float>(width - 1), y)) {
            return "could not draw grid: " + std::string{SDL_GetError()};
        }
    }

    if (last_frame_.has_value()) {
        const auto points = build_line_points(*last_frame_, bounds_, width, height);
        render_points_.resize(points.size());
        for (std::size_t index = 0; index < points.size(); ++index) {
            render_points_[index] = {points[index].x, points[index].y};
        }
        if (!SDL_SetRenderDrawColor(renderer_, 65, 220, 170, 255)) {
            return "could not set spectrum color: " +
                   std::string{SDL_GetError()};
        }
        if (render_points_.size() >= 2 &&
            !SDL_RenderLines(renderer_, render_points_.data(),
                             static_cast<int>(render_points_.size()))) {
            return "could not draw spectrum: " + std::string{SDL_GetError()};
        }
    }

    if (!SDL_RenderPresent(renderer_)) {
        return "could not present renderer: " + std::string{SDL_GetError()};
    }
    return std::nullopt;
}

}  // namespace spectrum
