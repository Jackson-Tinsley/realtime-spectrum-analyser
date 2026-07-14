// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "display/sdl_spectrum_view.hpp"

#include <cassert>
#include <cmath>
#include <numbers>

int main() {
    spectrum::SpectrumFrame frame;
    frame.sample_rate = 44100;
    frame.fft_size = 4096;
    frame.bin_hz = static_cast<float>(frame.sample_rate) / frame.fft_size;
    frame.magnitudes_db.resize(frame.fft_size / 2 + 1);
    for (std::size_t bin = 0; bin < frame.magnitudes_db.size(); ++bin) {
        frame.magnitudes_db[bin] = -80.0F + 20.0F * std::sin(
            static_cast<float>(bin) * std::numbers::pi_v<float> / 200.0F);
    }

    spectrum::SdlSpectrumView view{640, 360, true};
    assert(view.poll());
    const spectrum::Diagnostics diagnostics{};
    const auto error = view.render(&frame, diagnostics);
    assert(!error.has_value());
}
