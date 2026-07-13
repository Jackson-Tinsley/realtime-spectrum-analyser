#pragma once

#include <cstdint>

namespace spectrum {

enum class SampleEncoding { Signed16, Signed24, Signed32, Float32 };

struct AudioFormat {
    std::uint32_t sample_rate{};
    std::uint16_t channels{};
    SampleEncoding encoding{SampleEncoding::Float32};
};

}  // namespace spectrum
