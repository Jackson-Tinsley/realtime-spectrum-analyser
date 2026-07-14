// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/audio_format.hpp"

#include <cstddef>
#include <span>

namespace spectrum {

[[nodiscard]] std::size_t convert_interleaved_to_mono(
    const void* input, std::size_t frames, const AudioFormat& format,
    std::span<float> output) noexcept;

}  // namespace spectrum
