// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/audio_block.hpp"
#include "spectrum/audio_format.hpp"

#include <functional>
#include <optional>
#include <string>

namespace spectrum {

using PublishBlock = std::function<void(const AudioBlock&)>;

class AudioSource {
public:
    virtual ~AudioSource() = default;
    [[nodiscard]] virtual std::optional<std::string> start(
        PublishBlock publish) = 0;
    virtual void request_stop() noexcept = 0;
    virtual void join() = 0;
    [[nodiscard]] virtual AudioFormat format() const noexcept = 0;
    [[nodiscard]] virtual bool finished() const noexcept = 0;
};

}  // namespace spectrum
