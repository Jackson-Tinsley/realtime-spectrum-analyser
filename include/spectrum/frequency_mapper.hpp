// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/spectrum_frame.hpp"

#include <vector>

namespace spectrum {

struct PlotBounds {
    float min_hz{20.0F};
    float max_hz{20000.0F};
    float min_db{-120.0F};
    float max_db{0.0F};
};

struct PlotPoint {
    float x{};
    float y{};
};

[[nodiscard]] std::vector<PlotPoint> build_line_points(
    const SpectrumFrame& frame, const PlotBounds& bounds, int width, int height);

}  // namespace spectrum
