// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "platform/miniaudio_context.hpp"
#include "spectrum/audio_source.hpp"

#include <miniaudio.h>

#include <atomic>
#include <string>

namespace spectrum {

class CaptureSource final : public AudioSource {
public:
    CaptureSource(MiniaudioContext& context, std::string device_selector);
    ~CaptureSource() override;

    [[nodiscard]] std::optional<std::string> start(PublishBlock publish) override;
    void request_stop() noexcept override;
    void join() override;
    [[nodiscard]] AudioFormat format() const noexcept override;
    [[nodiscard]] bool finished() const noexcept override;

private:
    static void data_callback(ma_device* device, void* output,
                              const void* input, ma_uint32 frame_count);
    void publish_frames(const void* input, std::size_t frame_count) noexcept;

    MiniaudioContext& context_;
    std::string selector_;
    ma_device device_{};
    AudioFormat format_{};
    PublishBlock publish_;
    std::uint64_t sequence_{};
    std::atomic<bool> initialized_{false};
    std::atomic<bool> started_{false};
    std::atomic<bool> finished_{false};
};

}  // namespace spectrum
