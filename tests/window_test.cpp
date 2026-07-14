// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/window.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <stdexcept>

namespace {

void expect_near(float actual, float expected, float tolerance = 1.0e-6F) {
    assert(std::abs(actual - expected) < tolerance);
}

}  // namespace

int main() {
    using spectrum::BlackmanHarrisWindow;

    {
        bool threw = false;
        try {
            const BlackmanHarrisWindow window{0};
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        assert(threw);
    }

    {
        BlackmanHarrisWindow window{1};
        std::array<float, 1> samples{0.75F};
        window.apply(samples);
        assert(window.size() == 1);
        expect_near(window.coherent_gain(), 1.0F);
        expect_near(samples[0], 0.75F);
    }

    {
        BlackmanHarrisWindow window{8};
        std::array<float, 8> samples{1, 1, 1, 1, 1, 1, 1, 1};
        window.apply(samples);
        float sum = 0.0F;
        for (std::size_t index = 0; index < samples.size(); ++index) {
            assert(std::isfinite(samples[index]));
            expect_near(samples[index], samples[samples.size() - 1 - index]);
            sum += samples[index];
        }
        expect_near(samples.front(), 0.00006F, 1.0e-5F);
        expect_near(samples.back(), 0.00006F, 1.0e-5F);
        expect_near(window.coherent_gain(), sum / samples.size());
    }

    {
        BlackmanHarrisWindow window{8};
        std::array<float, 4> wrong_size{};
        bool threw = false;
        try {
            window.apply(wrong_size);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        assert(threw);
    }
}
