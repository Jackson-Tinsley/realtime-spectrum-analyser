// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/pcm_converter.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>

namespace {

void expect_near(float actual, float expected, float tolerance = 1.0e-6F) {
    assert(std::abs(actual - expected) < tolerance);
}

}  // namespace

int main() {
    using namespace spectrum;

    {
        constexpr std::array<std::int16_t, 3> input{-32768, 0, 32767};
        std::array<float, 3> output{};
        const AudioFormat format{44100, 1, SampleEncoding::Signed16};
        assert(convert_interleaved_to_mono(input.data(), 3, format, output) == 3);
        expect_near(output[0], -1.0F);
        expect_near(output[1], 0.0F);
        expect_near(output[2], 32767.0F / 32768.0F);
    }
    {
        constexpr std::array<std::int16_t, 2> input{32767, -32768};
        std::array<float, 1> output{};
        const AudioFormat format{44100, 2, SampleEncoding::Signed16};
        assert(convert_interleaved_to_mono(input.data(), 1, format, output) == 1);
        expect_near(output[0], -1.0F / 65536.0F);
    }
    {
        constexpr std::array<std::uint8_t, 6> input{
            0x00, 0x00, 0x80, 0xFF, 0xFF, 0x7F};
        std::array<float, 2> output{};
        const AudioFormat format{48000, 1, SampleEncoding::Signed24};
        assert(convert_interleaved_to_mono(input.data(), 2, format, output) == 2);
        expect_near(output[0], -1.0F);
        expect_near(output[1], 8388607.0F / 8388608.0F);
    }
    {
        constexpr std::array<std::int32_t, 2> input{
            static_cast<std::int32_t>(0x80000000U), 0x7FFFFFFF};
        std::array<float, 2> output{};
        const AudioFormat format{96000, 1, SampleEncoding::Signed32};
        assert(convert_interleaved_to_mono(input.data(), 2, format, output) == 2);
        expect_near(output[0], -1.0F);
        expect_near(output[1], 1.0F, 1.0e-6F);
    }
    {
        constexpr std::array<float, 4> input{1.25F, -0.25F, -1.25F, 0.25F};
        std::array<float, 2> output{};
        const AudioFormat format{192000, 2, SampleEncoding::Float32};
        assert(convert_interleaved_to_mono(input.data(), 2, format, output) == 2);
        expect_near(output[0], 0.375F);
        expect_near(output[1], -0.375F);
    }
    {
        constexpr std::array<std::int16_t, 3> input{1, 2, 3};
        std::array<float, 2> output{};
        const AudioFormat format{44100, 1, SampleEncoding::Signed16};
        assert(convert_interleaved_to_mono(input.data(), 3, format, output) == 2);
        assert(convert_interleaved_to_mono(nullptr, 3, format, output) == 0);
    }
}
