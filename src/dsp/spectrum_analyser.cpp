// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/spectrum_analyser.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace spectrum {

SpectrumAnalyser::SpectrumAnalyser(const std::uint32_t sample_rate,
                                   const std::size_t fft_size)
    : sample_rate_(sample_rate),
      fft_size_(fft_size),
      hop_size_(fft_size / 2),
      frame_(fft_size),
      fft_output_(fft_size),
      window_(fft_size),
      fft_(fft_size) {
    if (sample_rate == 0) {
        throw std::invalid_argument{"sample rate must be greater than zero"};
    }
    history_.reserve(fft_size + 1024);
    spectrum_.sample_rate = sample_rate;
    spectrum_.fft_size = fft_size;
    spectrum_.bin_hz = static_cast<float>(sample_rate) /
                       static_cast<float>(fft_size);
    spectrum_.magnitudes_db.resize(fft_size / 2 + 1);
}

void SpectrumAnalyser::push(
    const std::span<const float> samples,
    const std::function<void(const SpectrumFrame&)>& publish) {
    history_.insert(history_.end(), samples.begin(), samples.end());
    while (history_.size() >= fft_size_) {
        analyse(publish);
        history_.erase(history_.begin(), history_.begin() +
                                             static_cast<std::ptrdiff_t>(hop_size_));
    }
}

void SpectrumAnalyser::analyse(
    const std::function<void(const SpectrumFrame&)>& publish) {
    std::copy_n(history_.begin(), fft_size_, frame_.begin());
    const auto mean = std::accumulate(frame_.begin(), frame_.end(), 0.0) /
                      static_cast<double>(fft_size_);
    for (auto& sample : frame_) {
        sample -= static_cast<float>(mean);
    }

    window_.apply(frame_);
    fft_.transform_real(frame_, fft_output_);

    const auto base_scale =
        1.0F / (static_cast<float>(fft_size_) * window_.coherent_gain());
    const auto nyquist_bin = fft_size_ / 2;
    for (std::size_t bin = 0; bin <= nyquist_bin; ++bin) {
        const auto one_sided = (bin == 0 || bin == nyquist_bin) ? 1.0F : 2.0F;
        const auto amplitude = std::abs(fft_output_[bin]) * base_scale * one_sided;
        const auto db = 20.0F * std::log10(std::max(amplitude, 1.0e-6F));
        spectrum_.magnitudes_db[bin] = std::clamp(db, -120.0F, 0.0F);
    }

    spectrum_.sequence = sequence_++;
    publish(spectrum_);
}

}  // namespace spectrum
