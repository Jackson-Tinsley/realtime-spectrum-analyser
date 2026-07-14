// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/spectrum_analyser.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>
#include <vector>

namespace {

std::vector<float> sine(std::size_t size, std::size_t bin, float dc = 0.0F) {
    std::vector<float> samples(size);
    for (std::size_t index = 0; index < size; ++index) {
        samples[index] = dc + std::sin(
            2.0F * std::numbers::pi_v<float> * static_cast<float>(bin) *
            static_cast<float>(index) / static_cast<float>(size));
    }
    return samples;
}

std::size_t peak_bin(const spectrum::SpectrumFrame& frame) {
    return static_cast<std::size_t>(std::distance(
        frame.magnitudes_db.begin(),
        std::max_element(frame.magnitudes_db.begin(), frame.magnitudes_db.end())));
}

}  // namespace

int main() {
    using namespace spectrum;
    constexpr std::uint32_t sample_rate = 44100;
    constexpr std::size_t fft_size = 4096;

    {
        SpectrumAnalyser analyser{sample_rate, fft_size};
        std::vector<float> silence(fft_size);
        std::vector<SpectrumFrame> frames;
        analyser.push(silence, [&](const SpectrumFrame& frame) {
            frames.push_back(frame);
        });
        assert(frames.size() == 1);
        assert(frames[0].magnitudes_db.size() == fft_size / 2 + 1);
        assert(std::all_of(frames[0].magnitudes_db.begin(),
                           frames[0].magnitudes_db.end(),
                           [](float db) { return db == -120.0F; }));
    }

    {
        SpectrumAnalyser analyser{sample_rate, fft_size};
        const auto tone = sine(fft_size, 100);
        SpectrumFrame frame;
        analyser.push(tone, [&](const SpectrumFrame& published) {
            frame = published;
        });
        assert(std::abs(static_cast<long>(peak_bin(frame)) - 100L) <= 1);
        assert(std::abs(frame.magnitudes_db[100]) < 0.5F);
        assert(std::abs(frame.bin_hz -
                        static_cast<float>(sample_rate) / fft_size) < 1.0e-6F);
    }

    {
        SpectrumAnalyser analyser{sample_rate, fft_size};
        const auto tone_with_dc = sine(fft_size, 100, 0.25F);
        SpectrumFrame frame;
        analyser.push(tone_with_dc, [&](const SpectrumFrame& published) {
            frame = published;
        });
        assert(std::abs(static_cast<long>(peak_bin(frame)) - 100L) <= 1);
        assert(std::abs(frame.magnitudes_db[100]) < 0.5F);
        assert(frame.magnitudes_db[0] < -100.0F);
    }

    {
        SpectrumAnalyser analyser{sample_rate, fft_size};
        const auto tone = sine(fft_size + fft_size / 2, 100);
        std::vector<SpectrumFrame> frames;
        analyser.push(std::span{tone}.first(fft_size / 2),
                      [&](const SpectrumFrame& frame) { frames.push_back(frame); });
        assert(frames.empty());
        analyser.push(std::span{tone}.subspan(fft_size / 2, fft_size / 2),
                      [&](const SpectrumFrame& frame) { frames.push_back(frame); });
        assert(frames.size() == 1);
        analyser.push(std::span{tone}.last(fft_size / 2),
                      [&](const SpectrumFrame& frame) { frames.push_back(frame); });
        assert(frames.size() == 2);
        assert(frames[1].sequence > frames[0].sequence);
    }
}
