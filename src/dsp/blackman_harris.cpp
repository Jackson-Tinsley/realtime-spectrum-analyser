// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/window.hpp"

#include <cmath>
#include <numbers>
#include <numeric>
#include <stdexcept>

namespace spectrum {

BlackmanHarrisWindow::BlackmanHarrisWindow(const std::size_t size)
    : coefficients_(size) {
    if (size == 0) {
        throw std::invalid_argument{"window size must be greater than zero"};
    }
    if (size == 1) {
        coefficients_[0] = 1.0F;
        return;
    }

    constexpr double a0 = 0.35875;
    constexpr double a1 = 0.48829;
    constexpr double a2 = 0.14128;
    constexpr double a3 = 0.01168;
    const auto denominator = static_cast<double>(size - 1);

    for (std::size_t index = 0; index < size; ++index) {
        const auto phase = 2.0 * std::numbers::pi *
                           static_cast<double>(index) / denominator;
        coefficients_[index] = static_cast<float>(
            a0 - a1 * std::cos(phase) + a2 * std::cos(2.0 * phase) -
            a3 * std::cos(3.0 * phase));
    }

    coherent_gain_ =
        std::accumulate(coefficients_.begin(), coefficients_.end(), 0.0F) /
        static_cast<float>(size);
}

std::size_t BlackmanHarrisWindow::size() const noexcept {
    return coefficients_.size();
}

float BlackmanHarrisWindow::coherent_gain() const noexcept {
    return coherent_gain_;
}

void BlackmanHarrisWindow::apply(const std::span<float> samples) const {
    if (samples.size() != coefficients_.size()) {
        throw std::invalid_argument{"sample span must match window size"};
    }
    for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] *= coefficients_[index];
    }
}

}  // namespace spectrum
