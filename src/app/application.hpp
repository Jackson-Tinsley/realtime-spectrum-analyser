// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/audio_source.hpp"
#include "spectrum/config.hpp"
#include "spectrum/spectrum_view.hpp"

#include <functional>
#include <iosfwd>
#include <memory>

namespace spectrum {

struct ApplicationPorts {
    std::function<std::unique_ptr<AudioSource>(const AppConfig&)> make_source;
    std::function<std::unique_ptr<SpectrumView>()> make_view;
    std::function<void(std::ostream&)> list_devices;
    std::ostream& output;
    std::ostream& errors;
};

[[nodiscard]] int run_application(const AppConfig& config,
                                  ApplicationPorts& ports);

}  // namespace spectrum
