// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/diagnostics.hpp"
#include "spectrum/frequency_mapper.hpp"
#include "spectrum/spectrum_frame.hpp"
#include "spectrum/spectrum_view.hpp"

#include <SDL3/SDL.h>

#include <optional>
#include <string>
#include <vector>

namespace spectrum {

class SdlSpectrumView final : public SpectrumView {
public:
    explicit SdlSpectrumView(int width = 1000, int height = 600,
                             bool hidden = false);
    ~SdlSpectrumView();

    SdlSpectrumView(const SdlSpectrumView&) = delete;
    SdlSpectrumView& operator=(const SdlSpectrumView&) = delete;

    [[nodiscard]] bool poll() override;
    [[nodiscard]] std::optional<std::string> render(
        const SpectrumFrame* frame, const Diagnostics& diagnostics) override;

private:
    SDL_Window* window_{};
    SDL_Renderer* renderer_{};
    PlotBounds bounds_{};
    std::optional<SpectrumFrame> last_frame_;
    std::vector<SDL_FPoint> render_points_;
};

}  // namespace spectrum
