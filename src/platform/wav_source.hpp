// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/audio_source.hpp"

#include <miniaudio.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace spectrum {

class WavSource final : public AudioSource {
public:
    explicit WavSource(std::string path);
    ~WavSource() override;

    [[nodiscard]] std::optional<std::string> start(PublishBlock publish) override;
    void request_stop() noexcept override;
    void join() override;
    [[nodiscard]] AudioFormat format() const noexcept override;
    [[nodiscard]] bool finished() const noexcept override;

private:
    void run(PublishBlock publish);

    std::string path_;
    ma_decoder decoder_{};
    AudioFormat format_{};
    ma_format native_format_{ma_format_unknown};
    std::thread thread_;
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> finished_{false};
    std::mutex stop_mutex_;
    std::condition_variable stop_condition_;
};

}  // namespace spectrum
