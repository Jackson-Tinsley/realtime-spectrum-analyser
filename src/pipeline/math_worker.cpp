// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/math_worker.hpp"

#include <chrono>
#include <stdexcept>

namespace spectrum {

MathWorker::MathWorker(const std::uint32_t sample_rate,
                       const std::size_t fft_size)
    : analyser_(sample_rate, fft_size) {}

MathWorker::~MathWorker() {
    request_stop();
    join();
}

void MathWorker::start() {
    if (thread_.joinable()) {
        throw std::logic_error{"Math worker is already running"};
    }
    stop_requested_.store(false, std::memory_order_release);
    thread_ = std::thread{[this] { run(); }};
}

bool MathWorker::enqueue(const AudioBlock& block) noexcept {
    const auto dropped_before = input_.dropped();
    accepted_blocks_.fetch_add(1, std::memory_order_release);
    const auto pushed = input_.try_push(block);
    if (!pushed || input_.dropped() != dropped_before) {
        accepted_blocks_.fetch_sub(1, std::memory_order_release);
    }
    if (pushed) {
        wake_condition_.notify_one();
    }
    return pushed;
}

bool MathWorker::idle() const noexcept {
    return processed_blocks_.load(std::memory_order_acquire) >=
           accepted_blocks_.load(std::memory_order_acquire);
}

bool MathWorker::try_pop_latest(SpectrumFrame& frame) noexcept {
    SpectrumFrame candidate;
    if (!output_.try_pop(candidate)) {
        return false;
    }
    frame = std::move(candidate);
    while (output_.try_pop(candidate)) {
        frame = std::move(candidate);
    }
    return true;
}

void MathWorker::request_stop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
    wake_condition_.notify_all();
}

void MathWorker::join() {
    if (thread_.joinable()) {
        thread_.join();
    }
}

std::uint64_t MathWorker::dropped_audio_blocks() const noexcept {
    return input_.dropped();
}

std::uint64_t MathWorker::dropped_spectrum_frames() const noexcept {
    return output_.dropped();
}

void MathWorker::run() {
    AudioBlock block;
    while (!stop_requested_.load(std::memory_order_acquire)) {
        if (input_.try_pop(block)) {
            analyser_.push(
                std::span<const float>{block.samples.data(), block.size},
                [this](const SpectrumFrame& frame) {
                    auto copy = frame;
                    static_cast<void>(output_.try_push(std::move(copy)));
                });
            processed_blocks_.fetch_add(1, std::memory_order_release);
            continue;
        }

        std::unique_lock lock{wake_mutex_};
        wake_condition_.wait_for(
            lock, std::chrono::milliseconds{5},
            [this] { return stop_requested_.load(std::memory_order_acquire); });
    }
}

}  // namespace spectrum
