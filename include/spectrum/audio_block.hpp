// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace spectrum {

struct AudioBlock {
    static constexpr std::size_t capacity = 1024;

    std::array<float, capacity> samples{};
    std::size_t size{};
    std::uint32_t sample_rate{};
    std::uint64_t sequence{};
};

}  // namespace spectrum
