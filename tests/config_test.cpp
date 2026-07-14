// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/config.hpp"

#include <cassert>
#include <initializer_list>
#include <span>
#include <string_view>

int main() {
    using namespace spectrum;

    const auto parse = [](std::initializer_list<std::string_view> args) {
        return parse_config(
            std::span<const std::string_view>{args.begin(), args.size()});
    };

    assert(parse({}).config.source_mode == SourceMode::DefaultCapture);
    assert(parse({"--fft-size", "8192"}).config.fft_size == 8192);
    assert(parse({"--fft-size", "1000"}).error.has_value());
    assert(parse({"--wav", "tone.wav", "--input-device", "Mic"})
               .error.has_value());
    assert(parse({"--wav", "tone.wav"}).config.source_mode == SourceMode::Wav);
    assert(parse({"--list-devices"}).config.list_devices);
    assert(parse({"--help"}).config.show_help);
}
