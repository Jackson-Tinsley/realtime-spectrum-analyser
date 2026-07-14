// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/wav_source.hpp"

#include "spectrum/pcm_converter.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <vector>

namespace spectrum {
namespace {

SampleEncoding to_encoding(const ma_format format) {
    switch (format) {
        case ma_format_s16:
            return SampleEncoding::Signed16;
        case ma_format_s24:
            return SampleEncoding::Signed24;
        case ma_format_s32:
            return SampleEncoding::Signed32;
        case ma_format_f32:
            return SampleEncoding::Float32;
        default:
            throw std::runtime_error{"WAV sample encoding is not supported"};
    }
}

}  // namespace

WavSource::WavSource(std::string path) : path_(std::move(path)) {
    if (ma_decoder_init_file(path_.c_str(), nullptr, &decoder_) != MA_SUCCESS) {
        throw std::runtime_error{"could not decode WAV file: " + path_};
    }

    ma_uint32 channels = 0;
    ma_uint32 sample_rate = 0;
    if (ma_decoder_get_data_format(&decoder_, &native_format_, &channels,
                                   &sample_rate, nullptr, 0) != MA_SUCCESS) {
        ma_decoder_uninit(&decoder_);
        throw std::runtime_error{"could not read WAV format: " + path_};
    }
    try {
        format_ = {sample_rate, static_cast<std::uint16_t>(channels),
                   to_encoding(native_format_)};
    } catch (...) {
        ma_decoder_uninit(&decoder_);
        throw;
    }
}

WavSource::~WavSource() {
    request_stop();
    join();
    ma_decoder_uninit(&decoder_);
}

std::optional<std::string> WavSource::start(PublishBlock publish) {
    if (thread_.joinable()) {
        return "WAV source is already running";
    }
    stop_requested_.store(false, std::memory_order_release);
    finished_.store(false, std::memory_order_release);
    thread_ = std::thread{[this, publish = std::move(publish)]() mutable {
        run(std::move(publish));
    }};
    return std::nullopt;
}

void WavSource::request_stop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
    stop_condition_.notify_all();
}

void WavSource::join() {
    if (thread_.joinable()) {
        thread_.join();
    }
}

AudioFormat WavSource::format() const noexcept {
    return format_;
}

bool WavSource::finished() const noexcept {
    return finished_.load(std::memory_order_acquire);
}

void WavSource::run(PublishBlock publish) {
    const auto bytes_per_frame = ma_get_bytes_per_frame(native_format_,
                                                         format_.channels);
    std::vector<std::uint8_t> encoded(AudioBlock::capacity * bytes_per_frame);
    AudioBlock block;
    block.sample_rate = format_.sample_rate;
    std::uint64_t emitted_frames = 0;
    std::uint64_t sequence = 0;
    const auto started = std::chrono::steady_clock::now();

    while (!stop_requested_.load(std::memory_order_acquire)) {
        ma_uint64 frames_read = 0;
        const auto result = ma_decoder_read_pcm_frames(
            &decoder_, encoded.data(), AudioBlock::capacity, &frames_read);
        if (frames_read > 0) {
            block.size = convert_interleaved_to_mono(
                encoded.data(), static_cast<std::size_t>(frames_read), format_,
                block.samples);
            block.sequence = sequence++;
            publish(block);
            emitted_frames += frames_read;
            const auto target = started + std::chrono::duration_cast<
                                              std::chrono::steady_clock::duration>(
                                              std::chrono::duration<double>{
                                                  static_cast<double>(emitted_frames) /
                                                  format_.sample_rate});
            std::unique_lock stop_lock{stop_mutex_};
            if (stop_condition_.wait_until(stop_lock, target, [this] {
                    return stop_requested_.load(std::memory_order_acquire);
                })) {
                break;
            }
        }
        if (result == MA_AT_END || frames_read == 0) {
            break;
        }
        if (result != MA_SUCCESS) {
            break;
        }
    }
    finished_.store(true, std::memory_order_release);
}

}  // namespace spectrum
