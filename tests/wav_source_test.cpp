#include "platform/wav_source.hpp"

#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>

namespace {

void write_u16(std::ofstream& output, std::uint16_t value) {
    output.put(static_cast<char>(value & 0xFFU));
    output.put(static_cast<char>((value >> 8U) & 0xFFU));
}

void write_u32(std::ofstream& output, std::uint32_t value) {
    write_u16(output, static_cast<std::uint16_t>(value & 0xFFFFU));
    write_u16(output, static_cast<std::uint16_t>(value >> 16U));
}

std::filesystem::path write_test_wav() {
    constexpr std::uint32_t sample_rate = 44100;
    constexpr std::uint32_t frames = 4410;
    constexpr std::uint16_t channels = 2;
    constexpr std::uint16_t bits = 16;
    constexpr std::uint32_t data_bytes = frames * channels * (bits / 8);
    const auto path = std::filesystem::temp_directory_path() /
                      "realtime-spectrum-analyser-test.wav";
    std::ofstream output{path, std::ios::binary | std::ios::trunc};
    output.write("RIFF", 4);
    write_u32(output, 36 + data_bytes);
    output.write("WAVEfmt ", 8);
    write_u32(output, 16);
    write_u16(output, 1);
    write_u16(output, channels);
    write_u32(output, sample_rate);
    write_u32(output, sample_rate * channels * (bits / 8));
    write_u16(output, channels * (bits / 8));
    write_u16(output, bits);
    output.write("data", 4);
    write_u32(output, data_bytes);
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        write_u16(output, static_cast<std::uint16_t>(1000));
        write_u16(output, static_cast<std::uint16_t>(3000));
    }
    return path;
}

}  // namespace

int main() {
    using namespace spectrum;
    const auto path = write_test_wav();
    WavSource source{path.string()};
    assert(source.format().sample_rate == 44100);
    assert(source.format().channels == 2);
    assert(source.format().encoding == SampleEncoding::Signed16);

    std::mutex mutex;
    std::vector<AudioBlock> blocks;
    const auto started = std::chrono::steady_clock::now();
    const auto error = source.start([&](const AudioBlock& block) {
        std::scoped_lock lock{mutex};
        blocks.push_back(block);
    });
    assert(!error.has_value());
    source.join();
    const auto elapsed = std::chrono::steady_clock::now() - started;

    std::size_t samples = 0;
    std::uint64_t expected_sequence = 0;
    for (const auto& block : blocks) {
        assert(block.sequence == expected_sequence++);
        samples += block.size;
        for (std::size_t index = 0; index < block.size; ++index) {
            assert(std::abs(block.samples[index] - 2000.0F / 32768.0F) <
                   1.0e-6F);
        }
    }
    assert(samples == 4410);
    assert(elapsed >= std::chrono::milliseconds{80});
    assert(elapsed < std::chrono::milliseconds{500});
    assert(source.finished());
    std::filesystem::remove(path);
}
