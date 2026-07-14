// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace spectrum {

class WindowFunction {
public:
    virtual ~WindowFunction() = default;
    [[nodiscard]] virtual std::size_t size() const noexcept = 0;
    [[nodiscard]] virtual float coherent_gain() const noexcept = 0;
    virtual void apply(std::span<float> samples) const = 0;
};

class BlackmanHarrisWindow final : public WindowFunction {
public:
    explicit BlackmanHarrisWindow(std::size_t size);

    [[nodiscard]] std::size_t size() const noexcept override;
    [[nodiscard]] float coherent_gain() const noexcept override;
    void apply(std::span<float> samples) const override;

private:
    std::vector<float> coefficients_;
    float coherent_gain_{1.0F};
};

}  // namespace spectrum
