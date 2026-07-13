#pragma once

#include "spectrum/audio_source.hpp"

#include <miniaudio.h>

#include <atomic>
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
    void run(std::stop_token stop_token, PublishBlock publish);

    std::string path_;
    ma_decoder decoder_{};
    AudioFormat format_{};
    ma_format native_format_{ma_format_unknown};
    std::jthread thread_;
    std::atomic<bool> finished_{false};
};

}  // namespace spectrum
