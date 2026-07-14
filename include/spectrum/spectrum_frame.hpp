// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace spectrum {

struct SpectrumFrame {
    std::uint32_t sample_rate{};
    std::size_t fft_size{};
    float bin_hz{};
    std::uint64_t sequence{};
    std::vector<float> magnitudes_db;
};

}  // namespace spectrum
