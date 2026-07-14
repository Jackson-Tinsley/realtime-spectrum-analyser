// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace spectrum {

class Radix2Fft {
public:
    explicit Radix2Fft(std::size_t size);

    [[nodiscard]] std::size_t size() const noexcept;
    void transform_real(std::span<const float> input,
                        std::span<std::complex<float>> output);

private:
    std::vector<std::size_t> bit_reversal_;
    std::vector<std::complex<float>> work_;
};

}  // namespace spectrum
