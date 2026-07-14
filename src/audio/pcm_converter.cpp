// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/pcm_converter.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace spectrum {
namespace {

float read_signed_16(const std::uint8_t* bytes) noexcept {
    std::int16_t value{};
    std::memcpy(&value, bytes, sizeof(value));
    return static_cast<float>(value) / 32768.0F;
}

float read_signed_24(const std::uint8_t* bytes) noexcept {
    std::int32_t value = static_cast<std::int32_t>(bytes[0]) |
                         (static_cast<std::int32_t>(bytes[1]) << 8) |
                         (static_cast<std::int32_t>(bytes[2]) << 16);
    if ((value & 0x00800000) != 0) {
        value |= static_cast<std::int32_t>(0xFF000000U);
    }
    return static_cast<float>(value) / 8388608.0F;
}

float read_signed_32(const std::uint8_t* bytes) noexcept {
    std::int32_t value{};
    std::memcpy(&value, bytes, sizeof(value));
    return static_cast<float>(value) / 2147483648.0F;
}

float read_float_32(const std::uint8_t* bytes) noexcept {
    float value{};
    std::memcpy(&value, bytes, sizeof(value));
    return std::clamp(value, -1.0F, 1.0F);
}

std::size_t bytes_per_sample(const SampleEncoding encoding) noexcept {
    switch (encoding) {
        case SampleEncoding::Signed16:
            return 2;
        case SampleEncoding::Signed24:
            return 3;
        case SampleEncoding::Signed32:
        case SampleEncoding::Float32:
            return 4;
    }
    return 0;
}

float read_sample(const std::uint8_t* bytes,
                  const SampleEncoding encoding) noexcept {
    switch (encoding) {
        case SampleEncoding::Signed16:
            return read_signed_16(bytes);
        case SampleEncoding::Signed24:
            return read_signed_24(bytes);
        case SampleEncoding::Signed32:
            return read_signed_32(bytes);
        case SampleEncoding::Float32:
            return read_float_32(bytes);
    }
    return 0.0F;
}

}  // namespace

std::size_t convert_interleaved_to_mono(
    const void* input, const std::size_t frames, const AudioFormat& format,
    const std::span<float> output) noexcept {
    if (input == nullptr || format.sample_rate == 0 || format.channels == 0) {
        return 0;
    }

    const auto frame_count = std::min(frames, output.size());
    const auto sample_bytes = bytes_per_sample(format.encoding);
    const auto* bytes = static_cast<const std::uint8_t*>(input);

    for (std::size_t frame = 0; frame < frame_count; ++frame) {
        float sum = 0.0F;
        for (std::size_t channel = 0; channel < format.channels; ++channel) {
            const auto sample_index = frame * format.channels + channel;
            sum += read_sample(bytes + sample_index * sample_bytes,
                               format.encoding);
        }
        output[frame] = sum / static_cast<float>(format.channels);
    }
    return frame_count;
}

}  // namespace spectrum
