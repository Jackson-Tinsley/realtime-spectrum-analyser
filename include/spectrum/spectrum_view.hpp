// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/diagnostics.hpp"
#include "spectrum/spectrum_frame.hpp"

#include <optional>
#include <string>

namespace spectrum {

class SpectrumView {
public:
    virtual ~SpectrumView() = default;
    [[nodiscard]] virtual bool poll() = 0;
    [[nodiscard]] virtual std::optional<std::string> render(
        const SpectrumFrame* frame, const Diagnostics& diagnostics) = 0;
};

}  // namespace spectrum
