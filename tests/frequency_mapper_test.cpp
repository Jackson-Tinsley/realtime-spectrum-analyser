// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/frequency_mapper.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace {

spectrum::SpectrumFrame make_frame(std::uint32_t sample_rate, float bin_hz,
                                   std::size_t bins) {
    spectrum::SpectrumFrame frame;
    frame.sample_rate = sample_rate;
    frame.fft_size = (bins - 1) * 2;
    frame.bin_hz = bin_hz;
    frame.magnitudes_db.assign(bins, -120.0F);
    return frame;
}

}  // namespace

int main() {
    using namespace spectrum;
    constexpr int width = 1001;
    constexpr int height = 601;
    const PlotBounds bounds{};

    {
        auto frame = make_frame(40000, 20.0F, 1001);
        frame.magnitudes_db[1] = 0.0F;     // 20 Hz
        frame.magnitudes_db[10] = 0.0F;    // 200 Hz
        frame.magnitudes_db[1000] = 0.0F;  // 20 kHz
        const auto points = build_line_points(frame, bounds, width, height);
        assert(points.size() == width);
        assert(points.front().x == 0.0F && points.front().y == 0.0F);
        assert(std::abs(points[333].y) < 1.0F);
        assert(points.back().x == width - 1.0F && points.back().y == 0.0F);
    }

    {
        auto frame = make_frame(20000, 10.0F, 1001);
        frame.magnitudes_db[1000] = 0.0F;  // Nyquist at 10 kHz
        const auto points = build_line_points(frame, bounds, width, height);
        assert(points.back().y == 0.0F);
    }

    {
        auto frame = make_frame(40000, 20.0F, 1001);
        const auto points = build_line_points(frame, bounds, width, height);
        assert(std::all_of(points.begin(), points.end(), [](const PlotPoint& point) {
            return point.y == height - 1.0F;
        }));
    }

    assert(build_line_points(make_frame(40000, 20.0F, 1001), bounds, 0, height)
               .empty());
}
