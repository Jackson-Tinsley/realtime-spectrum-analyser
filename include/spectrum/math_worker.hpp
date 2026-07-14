// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "spectrum/audio_block.hpp"
#include "spectrum/spectrum_analyser.hpp"
#include "spectrum/spsc_queue.hpp"

#include <condition_variable>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <thread>

namespace spectrum {

class MathWorker {
public:
    MathWorker(std::uint32_t sample_rate, std::size_t fft_size);
    ~MathWorker();

    MathWorker(const MathWorker&) = delete;
    MathWorker& operator=(const MathWorker&) = delete;

    void start();
    [[nodiscard]] bool enqueue(const AudioBlock& block) noexcept;
    [[nodiscard]] bool try_pop_latest(SpectrumFrame& frame) noexcept;
    [[nodiscard]] bool idle() const noexcept;
    void request_stop() noexcept;
    void join();

    [[nodiscard]] std::uint64_t dropped_audio_blocks() const noexcept;
    [[nodiscard]] std::uint64_t dropped_spectrum_frames() const noexcept;

private:
    void run();

    SpectrumAnalyser analyser_;
    SpscQueue<AudioBlock, 8> input_;
    SpscQueue<SpectrumFrame, 3> output_;
    std::atomic<std::uint64_t> accepted_blocks_{};
    std::atomic<std::uint64_t> processed_blocks_{};
    std::atomic<bool> stop_requested_{false};
    std::mutex wake_mutex_;
    std::condition_variable_any wake_condition_;
    std::thread thread_;
};

}  // namespace spectrum
