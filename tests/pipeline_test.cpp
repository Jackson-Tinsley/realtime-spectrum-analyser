// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spectrum/math_worker.hpp"
#include "spectrum/spsc_queue.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

int main() {
    using namespace spectrum;

    {
        SpscQueue<int, 2> queue;
        assert(queue.try_push(1));
        assert(queue.try_push(2));
        assert(queue.try_push(3));
        int value{};
        assert(queue.try_pop(value) && value == 2);
        assert(queue.try_pop(value) && value == 3);
        assert(!queue.try_pop(value));
        assert(queue.dropped() == 1);
    }

    {
        SpscQueue<int, 64> queue;
        constexpr int count = 100000;
        std::atomic<bool> finished{false};
        std::thread producer([&] {
            for (int value = 0; value < count; ++value) {
                static_cast<void>(queue.try_push(value));
            }
            finished.store(true, std::memory_order_release);
        });
        int previous = -1;
        int value{};
        for (;;) {
            if (queue.try_pop(value)) {
                assert(value > previous);
                previous = value;
            } else if (finished.load(std::memory_order_acquire)) {
                break;
            } else {
                std::this_thread::yield();
            }
        }
        producer.join();
    }

    {
        constexpr std::uint32_t sample_rate = 44100;
        constexpr std::size_t fft_size = 4096;
        MathWorker idle_worker{sample_rate, fft_size};
        idle_worker.start();
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
        const auto stop_started = std::chrono::steady_clock::now();
        idle_worker.request_stop();
        idle_worker.join();
        const auto stop_elapsed =
            std::chrono::steady_clock::now() - stop_started;
        assert(stop_elapsed < std::chrono::milliseconds{250});
    }

    {
        constexpr std::uint32_t sample_rate = 44100;
        constexpr std::size_t fft_size = 4096;
        constexpr float tone_hz = 441.0F;
        MathWorker worker{sample_rate, fft_size};
        worker.start();
        assert(worker.idle());

        std::uint64_t sequence = 0;
        for (std::size_t offset = 0; offset < fft_size; offset += AudioBlock::capacity) {
            AudioBlock block;
            block.sample_rate = sample_rate;
            block.sequence = sequence++;
            block.size = std::min(AudioBlock::capacity, fft_size - offset);
            for (std::size_t index = 0; index < block.size; ++index) {
                const auto sample = static_cast<float>(offset + index);
                block.samples[index] = std::sin(
                    2.0F * std::numbers::pi_v<float> * tone_hz * sample /
                    static_cast<float>(sample_rate));
            }
            while (!worker.enqueue(block)) {
                std::this_thread::yield();
            }
        }
        assert(!worker.idle());

        SpectrumFrame frame;
        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::seconds{2};
        while (!worker.try_pop_latest(frame) &&
               std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
        assert(!frame.magnitudes_db.empty());
        while (!worker.idle() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
        }
        assert(worker.idle());
        const auto peak = static_cast<std::size_t>(std::distance(
            frame.magnitudes_db.begin(),
            std::max_element(frame.magnitudes_db.begin(),
                             frame.magnitudes_db.end())));
        assert(std::abs(static_cast<float>(peak) * frame.bin_hz - tone_hz) <=
               frame.bin_hz);

        worker.request_stop();
        worker.join();
    }
}
