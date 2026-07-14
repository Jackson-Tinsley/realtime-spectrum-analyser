// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/miniaudio_context.hpp"

#include <stdexcept>

namespace spectrum {

MiniaudioContext::MiniaudioContext() {
    if (ma_context_init(nullptr, 0, nullptr, &context_) != MA_SUCCESS) {
        throw std::runtime_error{"could not initialize the audio context"};
    }
}

MiniaudioContext::~MiniaudioContext() {
    ma_context_uninit(&context_);
}

std::vector<CaptureDeviceInfo> MiniaudioContext::capture_devices() {
    ma_device_info* playback_devices = nullptr;
    ma_uint32 playback_count = 0;
    ma_device_info* capture_devices = nullptr;
    ma_uint32 capture_count = 0;
    if (ma_context_get_devices(&context_, &playback_devices, &playback_count,
                               &capture_devices, &capture_count) != MA_SUCCESS) {
        throw std::runtime_error{"could not enumerate capture devices"};
    }

    std::vector<CaptureDeviceInfo> result;
    result.reserve(capture_count);
    for (ma_uint32 index = 0; index < capture_count; ++index) {
        result.push_back({std::to_string(index), capture_devices[index].name,
                          capture_devices[index].isDefault != 0});
    }
    return result;
}

ma_context* MiniaudioContext::native_handle() noexcept {
    return &context_;
}

}  // namespace spectrum
