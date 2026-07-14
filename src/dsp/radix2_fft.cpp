// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/fft.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace spectrum {
namespace {

bool is_power_of_two(const std::size_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

std::size_t reverse_bits(std::size_t value, const unsigned bit_count) {
    std::size_t reversed = 0;
    for (unsigned bit = 0; bit < bit_count; ++bit) {
        reversed = (reversed << 1U) | (value & 1U);
        value >>= 1U;
    }
    return reversed;
}

}  // namespace

Radix2Fft::Radix2Fft(const std::size_t size)
    : bit_reversal_(size), work_(size) {
    if (size < 2 || size > 32768 || !is_power_of_two(size)) {
        throw std::invalid_argument{
            "FFT size must be a power of two from 2 through 32768"};
    }

    unsigned bit_count = 0;
    for (auto value = size; value > 1; value >>= 1U) {
        ++bit_count;
    }
    for (std::size_t index = 0; index < size; ++index) {
        bit_reversal_[index] = reverse_bits(index, bit_count);
    }
}

std::size_t Radix2Fft::size() const noexcept {
    return work_.size();
}

void Radix2Fft::transform_real(
    const std::span<const float> input,
    const std::span<std::complex<float>> output) {
    if (input.size() != size() || output.size() != size()) {
        throw std::invalid_argument{"FFT input and output must match FFT size"};
    }

    for (std::size_t index = 0; index < size(); ++index) {
        work_[bit_reversal_[index]] = {input[index], 0.0F};
    }

    for (std::size_t length = 2; length <= size(); length <<= 1U) {
        const auto angle = static_cast<float>(
            -2.0 * std::numbers::pi / static_cast<double>(length));
        const std::complex<float> step{std::cos(angle), std::sin(angle)};
        const auto half = length / 2;

        for (std::size_t start = 0; start < size(); start += length) {
            std::complex<float> twiddle{1.0F, 0.0F};
            for (std::size_t offset = 0; offset < half; ++offset) {
                const auto even = work_[start + offset];
                const auto odd = work_[start + offset + half] * twiddle;
                work_[start + offset] = even + odd;
                work_[start + offset + half] = even - odd;
                twiddle *= step;
            }
        }
    }

    std::copy(work_.begin(), work_.end(), output.begin());
}

}  // namespace spectrum
