// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/config.hpp"

#include <charconv>

namespace spectrum {
namespace {

bool is_power_of_two(const std::size_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

}  // namespace

std::optional<std::string> validate_config(const AppConfig& config) {
    if (config.fft_size < 256 || config.fft_size > 32768 ||
        !is_power_of_two(config.fft_size)) {
        return "FFT size must be a power of two from 256 through 32768";
    }
    if (!(config.min_hz > 0.0F && config.min_hz < config.max_hz)) {
        return "frequency bounds must satisfy 0 < minimum < maximum";
    }
    if (!(config.min_db < config.max_db && config.max_db <= 0.0F)) {
        return "dB bounds must satisfy minimum < maximum <= 0";
    }
    if (config.source_mode == SourceMode::Wav && config.wav_path.empty()) {
        return "WAV input requires a path";
    }
    if (config.source_mode == SourceMode::SelectedCapture &&
        config.input_device.empty()) {
        return "selected capture input requires a device name or ID";
    }
    return std::nullopt;
}

ParseResult parse_config(const std::span<const std::string_view> arguments) {
    ParseResult result;
    bool wav_selected = false;
    bool device_selected = false;

    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const auto argument = arguments[index];
        if (argument == "--wav" || argument == "--input-device" ||
            argument == "--fft-size") {
            if (++index == arguments.size()) {
                result.error = std::string{argument} + " requires a value";
                return result;
            }
            const auto value = arguments[index];
            if (argument == "--wav") {
                wav_selected = true;
                result.config.wav_path = value;
                result.config.source_mode = SourceMode::Wav;
            } else if (argument == "--input-device") {
                device_selected = true;
                result.config.input_device = value;
                result.config.source_mode = SourceMode::SelectedCapture;
            } else {
                std::size_t fft_size{};
                const auto* begin = value.data();
                const auto* end = value.data() + value.size();
                const auto parsed = std::from_chars(begin, end, fft_size);
                if (parsed.ec != std::errc{} || parsed.ptr != end) {
                    result.error = "FFT size must be an integer";
                    return result;
                }
                result.config.fft_size = fft_size;
            }
        } else if (argument == "--list-devices") {
            result.config.list_devices = true;
        } else if (argument == "--help") {
            result.config.show_help = true;
        } else {
            result.error = "unknown option: " + std::string{argument};
            return result;
        }
    }

    if (wav_selected && device_selected) {
        result.error = "--wav and --input-device are mutually exclusive";
        return result;
    }
    result.error = validate_config(result.config);
    return result;
}

}  // namespace spectrum
