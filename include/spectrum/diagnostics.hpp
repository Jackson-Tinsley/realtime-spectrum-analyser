#pragma once

#include <cstdint>

namespace spectrum {

struct Diagnostics {
    std::uint64_t dropped_audio_blocks{};
    std::uint64_t dropped_spectrum_frames{};
};

}  // namespace spectrum
