// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/capture_source.hpp"

#include "spectrum/pcm_converter.hpp"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace spectrum {

CaptureSource::CaptureSource(MiniaudioContext& context,
                             std::string device_selector)
    : context_(context), selector_(std::move(device_selector)) {
    ma_device_id selected_id{};
    const ma_device_id* selected = nullptr;
    if (!selector_.empty()) {
        ma_device_info* playback_devices = nullptr;
        ma_uint32 playback_count = 0;
        ma_device_info* capture_devices = nullptr;
        ma_uint32 capture_count = 0;
        if (ma_context_get_devices(context_.native_handle(), &playback_devices,
                                   &playback_count, &capture_devices,
                                   &capture_count) != MA_SUCCESS) {
            throw std::runtime_error{"could not enumerate capture devices"};
        }
        for (ma_uint32 index = 0; index < capture_count; ++index) {
            if (selector_ == capture_devices[index].name ||
                selector_ == std::to_string(index)) {
                selected_id = capture_devices[index].id;
                selected = &selected_id;
                break;
            }
        }
        if (selected == nullptr) {
            throw std::runtime_error{"capture device was not found: " + selector_};
        }
    }

    auto config = ma_device_config_init(ma_device_type_capture);
    config.capture.pDeviceID = selected;
    config.capture.format = ma_format_s16;
    config.capture.channels = 0;
    config.sampleRate = 0;
    config.dataCallback = &CaptureSource::data_callback;
    config.pUserData = this;
    if (ma_device_init(context_.native_handle(), &config, &device_) != MA_SUCCESS) {
        throw std::runtime_error{"could not initialize capture device"};
    }
    format_ = {device_.sampleRate,
               static_cast<std::uint16_t>(device_.capture.channels),
               SampleEncoding::Signed16};
    initialized_.store(true, std::memory_order_release);
}

CaptureSource::~CaptureSource() {
    request_stop();
    if (initialized_.load(std::memory_order_acquire)) {
        ma_device_uninit(&device_);
    }
}

std::optional<std::string> CaptureSource::start(PublishBlock publish) {
    if (started_.load(std::memory_order_acquire)) {
        return "capture source is already running";
    }

    publish_ = std::move(publish);
    finished_.store(false, std::memory_order_release);
    if (ma_device_start(&device_) != MA_SUCCESS) {
        return "could not start capture device";
    }
    started_.store(true, std::memory_order_release);
    return std::nullopt;
}

void CaptureSource::request_stop() noexcept {
    if (started_.exchange(false, std::memory_order_acq_rel)) {
        ma_device_stop(&device_);
        finished_.store(true, std::memory_order_release);
    }
}

void CaptureSource::join() {}

AudioFormat CaptureSource::format() const noexcept {
    return format_;
}

bool CaptureSource::finished() const noexcept {
    return finished_.load(std::memory_order_acquire);
}

void CaptureSource::data_callback(ma_device* device, void*, const void* input,
                                  const ma_uint32 frame_count) {
    static_cast<CaptureSource*>(device->pUserData)
        ->publish_frames(input, frame_count);
}

void CaptureSource::publish_frames(const void* input,
                                   std::size_t frame_count) noexcept {
    const auto* bytes = static_cast<const std::uint8_t*>(input);
    const auto bytes_per_frame = format_.channels * sizeof(std::int16_t);
    while (frame_count > 0) {
        const auto chunk = std::min(frame_count, AudioBlock::capacity);
        AudioBlock block;
        block.sample_rate = format_.sample_rate;
        block.sequence = sequence_++;
        block.size = convert_interleaved_to_mono(bytes, chunk, format_,
                                                 block.samples);
        publish_(block);
        bytes += chunk * bytes_per_frame;
        frame_count -= chunk;
    }
}

}  // namespace spectrum
