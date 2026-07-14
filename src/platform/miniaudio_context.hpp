// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <miniaudio.h>

#include <string>
#include <vector>

namespace spectrum {

struct CaptureDeviceInfo {
    std::string id;
    std::string name;
    bool is_default{};
};

class MiniaudioContext {
public:
    MiniaudioContext();
    ~MiniaudioContext();

    MiniaudioContext(const MiniaudioContext&) = delete;
    MiniaudioContext& operator=(const MiniaudioContext&) = delete;

    [[nodiscard]] std::vector<CaptureDeviceInfo> capture_devices();
    [[nodiscard]] ma_context* native_handle() noexcept;

private:
    ma_context context_{};
};

}  // namespace spectrum
