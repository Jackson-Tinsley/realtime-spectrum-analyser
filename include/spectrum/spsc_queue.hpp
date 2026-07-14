// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <thread>
#include <type_traits>
#include <utility>

namespace spectrum {

template <typename T, std::size_t Capacity>
class SpscQueue {
    static_assert(Capacity > 0);
    static_assert(std::is_nothrow_copy_assignable_v<T> ||
                  std::is_nothrow_move_assignable_v<T>);

public:
    [[nodiscard]] bool try_push(const T& value) noexcept {
        return push_impl(value);
    }

    [[nodiscard]] bool try_push(T&& value) noexcept {
        return push_impl(std::move(value));
    }

    [[nodiscard]] bool try_pop(T& value) noexcept {
        lock_consumer();
        if (read_ == write_) {
            gate_.clear(std::memory_order_release);
            return false;
        }
        value = std::move(storage_[read_ % Capacity]);
        ++read_;
        gate_.clear(std::memory_order_release);
        return true;
    }

    [[nodiscard]] std::uint64_t dropped() const noexcept {
        return dropped_.load(std::memory_order_relaxed);
    }

private:
    template <typename U>
    bool push_impl(U&& value) noexcept {
        if (gate_.test_and_set(std::memory_order_acquire)) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        if (write_ - read_ == Capacity) {
            ++read_;
            dropped_.fetch_add(1, std::memory_order_relaxed);
        }
        storage_[write_ % Capacity] = std::forward<U>(value);
        ++write_;
        gate_.clear(std::memory_order_release);
        return true;
    }

    void lock_consumer() noexcept {
        while (gate_.test_and_set(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }

    std::array<T, Capacity> storage_{};
    std::size_t read_{};
    std::size_t write_{};
    mutable std::atomic_flag gate_ = ATOMIC_FLAG_INIT;
    std::atomic<std::uint64_t> dropped_{};
};

}  // namespace spectrum
