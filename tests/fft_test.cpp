// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/fft.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <complex>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

namespace {

std::vector<std::complex<float>> reference_dft(std::span<const float> input) {
    std::vector<std::complex<float>> output(input.size());
    for (std::size_t bin = 0; bin < input.size(); ++bin) {
        std::complex<double> sum{};
        for (std::size_t sample = 0; sample < input.size(); ++sample) {
            const auto phase = -2.0 * std::numbers::pi *
                               static_cast<double>(bin * sample) /
                               static_cast<double>(input.size());
            sum += static_cast<double>(input[sample]) *
                   std::complex<double>{std::cos(phase), std::sin(phase)};
        }
        output[bin] = static_cast<std::complex<float>>(sum);
    }
    return output;
}

void compare_with_reference(std::span<const float> input) {
    spectrum::Radix2Fft fft{input.size()};
    std::vector<std::complex<float>> actual(input.size());
    fft.transform_real(input, actual);
    const auto expected = reference_dft(input);
    for (std::size_t bin = 0; bin < input.size(); ++bin) {
        assert(std::abs(actual[bin] - expected[bin]) < 1.0e-4F);
    }
}

bool construction_throws(std::size_t size) {
    try {
        const spectrum::Radix2Fft fft{size};
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

}  // namespace

int main() {
    compare_with_reference(std::array<float, 4>{1, 0, 0, 0});
    compare_with_reference(std::array<float, 4>{1, 1, 1, 1});
    compare_with_reference(std::array<float, 8>{1, -1, 1, -1, 1, -1, 1, -1});
    compare_with_reference(std::array<float, 16>{
        0.25F, -0.5F, 0.75F, 1.0F, -0.25F, 0.0F, 0.125F, -0.75F,
        0.5F, 0.3F, -0.2F, 0.1F, -0.9F, 0.8F, -0.7F, 0.6F});

    assert(construction_throws(0));
    assert(construction_throws(1));
    assert(construction_throws(3));
    assert(construction_throws(1000));
    assert(construction_throws(65536));
    assert(!construction_throws(256));
    assert(!construction_throws(32768));

    spectrum::Radix2Fft fft{8};
    std::array<float, 4> short_input{};
    std::array<std::complex<float>, 8> output{};
    bool threw = false;
    try {
        fft.transform_real(short_input, output);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);
}
