// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/fft.hpp"
#include "spectrum/spectrum_frame.hpp"
#include "spectrum/window.hpp"

#include <complex>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace spectrum {

class SpectrumAnalyser {
public:
    SpectrumAnalyser(std::uint32_t sample_rate, std::size_t fft_size);

    void push(std::span<const float> samples,
              const std::function<void(const SpectrumFrame&)>& publish);

private:
    void analyse(const std::function<void(const SpectrumFrame&)>& publish);

    std::uint32_t sample_rate_;
    std::size_t fft_size_;
    std::size_t hop_size_;
    std::uint64_t sequence_{};
    std::vector<float> history_;
    std::vector<float> frame_;
    std::vector<std::complex<float>> fft_output_;
    BlackmanHarrisWindow window_;
    Radix2Fft fft_;
    SpectrumFrame spectrum_;
};

}  // namespace spectrum
