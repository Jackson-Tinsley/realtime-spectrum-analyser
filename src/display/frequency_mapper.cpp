// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/frequency_mapper.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace spectrum {

std::vector<PlotPoint> build_line_points(const SpectrumFrame& frame,
                                         const PlotBounds& bounds,
                                         const int width, const int height) {
    if (width <= 0 || height <= 0 || frame.sample_rate == 0 ||
        frame.bin_hz <= 0.0F || frame.magnitudes_db.empty() ||
        bounds.min_hz <= 0.0F || bounds.min_hz >= bounds.max_hz ||
        bounds.min_db >= bounds.max_db) {
        return {};
    }

    const auto max_hz = std::min(
        bounds.max_hz, static_cast<float>(frame.sample_rate) / 2.0F);
    if (max_hz <= bounds.min_hz) {
        return {};
    }

    const auto log_min = std::log10(bounds.min_hz);
    const auto log_range = std::log10(max_hz) - log_min;
    const auto empty = -std::numeric_limits<float>::infinity();
    std::vector<float> column_db(static_cast<std::size_t>(width), empty);

    for (std::size_t bin = 0; bin < frame.magnitudes_db.size(); ++bin) {
        const auto frequency = static_cast<float>(bin) * frame.bin_hz;
        if (frequency < bounds.min_hz || frequency > max_hz) {
            continue;
        }
        const auto normalized = (std::log10(frequency) - log_min) / log_range;
        const auto x = static_cast<std::size_t>(std::clamp(
            static_cast<int>(normalized * static_cast<float>(width - 1)),
            0, width - 1));
        column_db[x] = std::max(column_db[x], frame.magnitudes_db[bin]);
    }

    std::size_t previous = 0;
    while (previous < column_db.size() && column_db[previous] == empty) {
        ++previous;
    }
    if (previous == column_db.size()) {
        return {};
    }
    std::fill(column_db.begin(), column_db.begin() +
                                     static_cast<std::ptrdiff_t>(previous),
              column_db[previous]);

    for (std::size_t next = previous + 1; next < column_db.size(); ++next) {
        if (column_db[next] == empty) {
            continue;
        }
        const auto distance = static_cast<float>(next - previous);
        for (std::size_t index = previous + 1; index < next; ++index) {
            const auto amount = static_cast<float>(index - previous) / distance;
            column_db[index] = std::lerp(column_db[previous], column_db[next],
                                         amount);
        }
        previous = next;
    }
    std::fill(column_db.begin() + static_cast<std::ptrdiff_t>(previous + 1),
              column_db.end(), column_db[previous]);

    std::vector<PlotPoint> points(column_db.size());
    const auto db_range = bounds.max_db - bounds.min_db;
    for (std::size_t index = 0; index < column_db.size(); ++index) {
        const auto db = std::clamp(column_db[index], bounds.min_db, bounds.max_db);
        const auto normalized = (bounds.max_db - db) / db_range;
        points[index] = {static_cast<float>(index),
                         normalized * static_cast<float>(height - 1)};
    }
    return points;
}

}  // namespace spectrum
