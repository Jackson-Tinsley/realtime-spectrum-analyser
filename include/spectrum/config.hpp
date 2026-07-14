// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace spectrum {

enum class SourceMode { DefaultCapture, SelectedCapture, Wav };

struct AppConfig {
    SourceMode source_mode{SourceMode::DefaultCapture};
    std::string wav_path;
    std::string input_device;
    std::size_t fft_size{4096};
    bool list_devices{false};
    bool show_help{false};
    float min_hz{20.0F};
    float max_hz{20000.0F};
    float min_db{-120.0F};
    float max_db{0.0F};
};

struct ParseResult {
    AppConfig config;
    std::optional<std::string> error;
};

[[nodiscard]] std::optional<std::string> validate_config(
    const AppConfig& config);
[[nodiscard]] ParseResult parse_config(
    std::span<const std::string_view> arguments);

}  // namespace spectrum
