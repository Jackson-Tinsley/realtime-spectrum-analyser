# Realtime Spectrum Analyser Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a lightweight C++20 desktop application that analyzes live capture or a WAV file through a three-stage realtime pipeline and renders a logarithmic spectrum line graph.

**Architecture:** One executable contains a miniaudio-backed I/O producer, a project-owned DSP worker, and an SDL3 display on the main thread. Fixed-capacity queues carry normalized mono float PCM and immutable spectrum frames; the DSP core remains independent of platform libraries and is developed against deterministic tests.

**Tech Stack:** C++20, CMake 3.24+, CTest, miniaudio 0.11.25, SDL 3.4.10

## Global Constraints

- Support Windows, macOS, and Linux from one CMake build.
- Accept live capture without a WAV argument; default to the system capture device.
- Treat `--wav` and `--input-device` as mutually exclusive.
- Use normalized 32-bit float PCM internally and mono-mix stereo input.
- Accept power-of-two FFT sizes from 256 through 32768; default to 4096.
- Use a four-term Blackman-Harris window and 50 percent overlap.
- Keep the audio callback allocation-free, nonblocking, nonlogging, and nonthrowing.
- Bound all queues and favor recent data rather than accumulated latency.
- Keep the DSP core testable without miniaudio, SDL3, audio hardware, or a window.
- Render a resizable logarithmic line graph from 20 Hz to `min(20 kHz, Nyquist)` and -120 to 0 dBFS.

## File map

- `CMakeLists.txt`: targets, pinned dependencies, warnings, and CTest registration.
- `cmake/Dependencies.cmake`: FetchContent declarations for SDL3 and miniaudio.
- `include/spectrum/config.hpp`, `src/app/config.cpp`: CLI model, parsing, and validation.
- `include/spectrum/audio_format.hpp`, `src/audio/pcm_converter.cpp`: source metadata and project-owned PCM conversion/downmixing.
- `include/spectrum/audio_source.hpp`: platform-independent source callback contract.
- `src/platform/miniaudio_context.*`, `capture_source.*`, `wav_source.*`, `miniaudio_impl.cpp`: miniaudio ownership and source adapters.
- `include/spectrum/window.hpp`, `src/dsp/blackman_harris.cpp`: extensible window contract and initial implementation.
- `include/spectrum/fft.hpp`, `src/dsp/radix2_fft.cpp`: project-owned FFT.
- `include/spectrum/spectrum_analyser.hpp`, `src/dsp/spectrum_analyser.cpp`: overlap, DC removal, scaling, and spectrum frames.
- `include/spectrum/spsc_queue.hpp`: fixed-capacity, nonblocking SPSC transport.
- `include/spectrum/math_worker.hpp`, `src/pipeline/math_worker.cpp`: PCM-to-spectrum worker lifecycle.
- `include/spectrum/frequency_mapper.hpp`, `src/display/frequency_mapper.cpp`: platform-independent log-axis mapping.
- `src/display/sdl_spectrum_view.*`: SDL window, events, and line renderer.
- `src/app/application.*`, `src/main.cpp`: resource ownership, source selection, diagnostics, and shutdown.
- `tests/*.cpp`: one focused CTest executable per component plus a headless pipeline integration test.
- `scripts/setup`, `scripts/run`, `scripts/test`: stable project entry points.
- `README.md`: supported workflows and platform build instructions.

---

### Task 1: Build system and configuration model

**Files:**
- Create: `CMakeLists.txt`
- Create: `cmake/Dependencies.cmake`
- Create: `include/spectrum/config.hpp`
- Create: `src/app/config.cpp`
- Create: `tests/config_test.cpp`
- Modify: `.gitignore`

**Interfaces:**
- Produces: `spectrum::parse_config(std::span<const std::string_view>) -> ParseResult`
- Produces: `spectrum::validate_config(const AppConfig&) -> std::optional<std::string>`
- Produces: `AppConfig{SourceMode, wav_path, input_device, fft_size, list_devices, min_hz, max_hz, min_db, max_db}`

- [ ] **Step 1: Write the failing configuration tests**

```cpp
// tests/config_test.cpp
#include "spectrum/config.hpp"
#include <cassert>

int main() {
    using namespace spectrum;
    const auto parse = [](std::initializer_list<std::string_view> args) {
        return parse_config(std::span<const std::string_view>{args.begin(), args.size()});
    };
    assert(parse({}).config.source_mode == SourceMode::DefaultCapture);
    assert(parse({"--fft-size", "8192"}).config.fft_size == 8192);
    assert(parse({"--fft-size", "1000"}).error.has_value());
    assert(parse({"--wav", "tone.wav", "--input-device", "Mic"}).error.has_value());
    assert(parse({"--wav", "tone.wav"}).config.source_mode == SourceMode::Wav);
    assert(parse({"--list-devices"}).config.list_devices);
}
```

- [ ] **Step 2: Add the minimal CMake test target and verify failure**

```cmake
cmake_minimum_required(VERSION 3.24)
project(realtime_spectrum_analyser VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
add_library(spectrum_core src/app/config.cpp)
target_include_directories(spectrum_core PUBLIC include)
add_executable(config_test tests/config_test.cpp)
target_link_libraries(config_test PRIVATE spectrum_core)
add_test(NAME config_test COMMAND config_test)
```

Run: `cmake -S . -B build -DBUILD_TESTING=ON && cmake --build build && ctest --test-dir build -R config_test --output-on-failure`

Expected: build fails because `spectrum/config.hpp` and the parser do not exist.

- [ ] **Step 3: Implement the typed parser and validation**

```cpp
// include/spectrum/config.hpp
#pragma once
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace spectrum {
enum class SourceMode { DefaultCapture, SelectedCapture, Wav };
struct AppConfig {
    SourceMode source_mode{SourceMode::DefaultCapture};
    std::string wav_path;
    std::string input_device;
    std::size_t fft_size{4096};
    bool list_devices{false};
    float min_hz{20.0F}, max_hz{20000.0F};
    float min_db{-120.0F}, max_db{0.0F};
};
struct ParseResult { AppConfig config; std::optional<std::string> error; };
[[nodiscard]] std::optional<std::string> validate_config(const AppConfig& config);
[[nodiscard]] ParseResult parse_config(std::span<const std::string_view> args);
}
```

Implement `src/app/config.cpp` with an index-based argument loop. Recognize exactly `--wav`, `--input-device`, `--fft-size`, `--list-devices`, and `--help`; reject missing values and unknown flags. Parse the FFT size with `std::from_chars`, then require `256 <= size <= 32768 && (size & (size - 1)) == 0`. Require `0 < min_hz < max_hz`, `min_db < max_db <= 0`, and reject simultaneous WAV and selected-device modes.

- [ ] **Step 4: Pin dependencies without linking them into core tests**

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.10 GIT_SHALLOW TRUE)
FetchContent_Declare(miniaudio GIT_REPOSITORY https://github.com/mackron/miniaudio.git GIT_TAG 0.11.25 GIT_SHALLOW TRUE)
```

Add `.superpowers/` and `build-*/` to `.gitignore`. Include dependencies only for the application target in a later task so DSP tests configure offline after an initial dependency fetch.

- [ ] **Step 5: Run and commit**

Run: `cmake -S . -B build -DBUILD_TESTING=ON && cmake --build build && ctest --test-dir build -R config_test --output-on-failure`

Expected: `100% tests passed, 0 tests failed`.

```bash
git add CMakeLists.txt cmake/Dependencies.cmake include/spectrum/config.hpp src/app/config.cpp tests/config_test.cpp .gitignore
git commit -m "build: establish CMake project and configuration"
```

### Task 2: PCM conversion and stream metadata

**Files:**
- Create: `include/spectrum/audio_format.hpp`
- Create: `include/spectrum/pcm_converter.hpp`
- Create: `src/audio/pcm_converter.cpp`
- Create: `tests/pcm_converter_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: `AudioFormat{sample_rate, channels, SampleEncoding}`
- Produces: `convert_interleaved_to_mono(const void*, size_t, const AudioFormat&, std::span<float>) -> size_t`

- [ ] **Step 1: Write conversion tests**

Test exact cases in `tests/pcm_converter_test.cpp`: `int16_t{-32768,0,32767}` maps to `{-1,0,32767/32768}`, stereo `{1,-1}` mixes to zero, signed 24-bit little-endian extremes map within `1e-6` of `-1` and `1`, signed 32-bit maps to normalized float, and float input is copied and stereo-mixed. Use `assert(std::abs(actual-expected) < tolerance)` and assert that a too-small destination span converts only its capacity.

- [ ] **Step 2: Register and run the failing test**

Add `src/audio/pcm_converter.cpp` to `spectrum_core`, create `pcm_converter_test`, link it to `spectrum_core`, and register it with CTest.

Run: `cmake --build build && ctest --test-dir build -R pcm_converter_test --output-on-failure`

Expected: compile failure for missing converter declarations.

- [ ] **Step 3: Implement all initial conversion paths**

```cpp
namespace spectrum {
enum class SampleEncoding { Signed16, Signed24, Signed32, Float32 };
struct AudioFormat { std::uint32_t sample_rate; std::uint16_t channels; SampleEncoding encoding; };
std::size_t convert_interleaved_to_mono(const void* input, std::size_t frames,
                                        const AudioFormat& format,
                                        std::span<float> output) noexcept;
}
```

Implement a no-allocation loop over `min(frames, output.size())`. Decode signed 24-bit bytes with explicit sign extension; normalize integers by `32768.0F`, `8388608.0F`, and `2147483648.0F`; average all source channels using a float accumulator; clamp external float input to `[-1,1]`. Return converted frame count and return zero for null input, zero channels, or zero sample rate.

- [ ] **Step 4: Verify and commit**

Run: `cmake --build build && ctest --test-dir build -R pcm_converter_test --output-on-failure`

Expected: test passes.

```bash
git add CMakeLists.txt include/spectrum/audio_format.hpp include/spectrum/pcm_converter.hpp src/audio/pcm_converter.cpp tests/pcm_converter_test.cpp
git commit -m "feat: convert PCM sources to normalized mono float"
```

### Task 3: Blackman-Harris window abstraction

**Files:**
- Create: `include/spectrum/window.hpp`
- Create: `src/dsp/blackman_harris.cpp`
- Create: `tests/window_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: abstract `WindowFunction::size()`, `coherent_gain()`, and `apply(std::span<float>)`
- Produces: `BlackmanHarrisWindow(std::size_t)`

- [ ] **Step 1: Write the failing window tests**

Construct sizes 1 and 8. Assert size-1 coefficient behavior is finite and applying it preserves the sample. For size 8, apply to all ones, assert symmetry, assert the endpoints are approximately `0.00006`, assert all values are finite, and assert `coherent_gain()` equals the coefficient mean within `1e-6`.

- [ ] **Step 2: Register the test and verify failure**

Run: `cmake --build build && ctest --test-dir build -R window_test --output-on-failure`

Expected: compile failure for missing `spectrum/window.hpp`.

- [ ] **Step 3: Implement the interface and four-term window**

```cpp
class WindowFunction {
public:
    virtual ~WindowFunction() = default;
    [[nodiscard]] virtual std::size_t size() const noexcept = 0;
    [[nodiscard]] virtual float coherent_gain() const noexcept = 0;
    virtual void apply(std::span<float> samples) const = 0;
};

class BlackmanHarrisWindow final : public WindowFunction {
public:
    explicit BlackmanHarrisWindow(std::size_t size);
    std::size_t size() const noexcept override;
    float coherent_gain() const noexcept override;
    void apply(std::span<float> samples) const override;
private:
    std::vector<float> coefficients_;
    float coherent_gain_{1.0F};
};
```

Generate `a0 - a1*cos(x) + a2*cos(2x) - a3*cos(3x)` with coefficients `0.35875`, `0.48829`, `0.14128`, `0.01168` and `x=2*pi*n/(N-1)`. For `N==1`, use coefficient 1. Throw `std::invalid_argument` if the applied span size differs.

- [ ] **Step 4: Verify and commit**

Run all current tests and expect three passing tests.

```bash
git add CMakeLists.txt include/spectrum/window.hpp src/dsp/blackman_harris.cpp tests/window_test.cpp
git commit -m "feat: add Blackman-Harris analysis window"
```

### Task 4: Iterative radix-2 FFT

**Files:**
- Create: `include/spectrum/fft.hpp`
- Create: `src/dsp/radix2_fft.cpp`
- Create: `tests/fft_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: `Radix2Fft(std::size_t)`, `size()`, and `transform_real(std::span<const float>, std::span<std::complex<float>>)`

- [ ] **Step 1: Write FFT tests with a local reference DFT**

In `tests/fft_test.cpp`, implement a direct `O(N^2)` DFT used only for sizes 4, 8, and 16. Compare every complex bin for impulse, constant, alternating-sign, and deterministic mixed inputs with tolerance `1e-4`. Assert construction rejects sizes 0, 3, 1000, and 65536 and accepts 256 through 32768 powers of two. Assert wrong input/output span sizes throw.

- [ ] **Step 2: Register and confirm the missing implementation fails**

Run: `cmake --build build && ctest --test-dir build -R fft_test --output-on-failure`

Expected: compile failure for missing FFT declarations.

- [ ] **Step 3: Implement bit reversal and butterfly stages**

Preallocate working complex storage and a bit-reversal table in the constructor. Copy real samples to complex values, reorder by the table, then iterate lengths `2,4,...,N`; use `exp(-2*pi*i/length)` twiddles and in-place butterflies. Copy the completed transform into the caller-provided output span. Do not normalize the forward transform.

```cpp
class Radix2Fft {
public:
    explicit Radix2Fft(std::size_t size);
    [[nodiscard]] std::size_t size() const noexcept;
    void transform_real(std::span<const float> input,
                        std::span<std::complex<float>> output);
private:
    std::vector<std::size_t> bit_reversal_;
    std::vector<std::complex<float>> work_;
};
```

- [ ] **Step 4: Verify and commit**

Run all tests; expected: four passing CTest entries.

```bash
git add CMakeLists.txt include/spectrum/fft.hpp src/dsp/radix2_fft.cpp tests/fft_test.cpp
git commit -m "feat: implement radix-2 FFT"
```

### Task 5: Spectrum analysis, overlap, and dBFS scaling

**Files:**
- Create: `include/spectrum/spectrum_frame.hpp`
- Create: `include/spectrum/spectrum_analyser.hpp`
- Create: `src/dsp/spectrum_analyser.cpp`
- Create: `tests/spectrum_analyser_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: `SpectrumFrame{sample_rate, fft_size, bin_hz, sequence, magnitudes_db}`
- Produces: `SpectrumAnalyser::push(std::span<const float>, callback)` emitting zero or more frames

- [ ] **Step 1: Write deterministic analyser tests**

At 44100 Hz with FFT size 4096, feed silence and assert every published value is `-120 dBFS`. Feed a bin-centered full-scale sine at bin 100 and assert the peak bin is 100 within one bin and its corrected magnitude is within 0.5 dB of 0 dBFS. Feed a sine plus DC and assert DC removal leaves the tone peak unchanged. Feed two half-hop blocks and assert exactly one frame; feed another half-hop and assert a second frame with increasing sequence.

- [ ] **Step 2: Register and run the failing test**

Expected: missing analyser declarations or linker symbols.

- [ ] **Step 3: Implement the analyser**

```cpp
struct SpectrumFrame {
    std::uint32_t sample_rate{};
    std::size_t fft_size{};
    float bin_hz{};
    std::uint64_t sequence{};
    std::vector<float> magnitudes_db;
};

class SpectrumAnalyser {
public:
    SpectrumAnalyser(std::uint32_t sample_rate, std::size_t fft_size);
    void push(std::span<const float> samples,
              const std::function<void(const SpectrumFrame&)>& publish);
private:
    std::size_t hop_size_;
    std::vector<float> history_, frame_;
    BlackmanHarrisWindow window_;
    Radix2Fft fft_;
};
```

Use a circular history buffer and emit after the first `N` samples, then every `N/2` samples. Copy the chronological frame, subtract its mean, apply the window, transform, and retain `N/2+1` bins. Compute one-sided amplitude as `abs(X[k]) * 2 / (N * coherent_gain)` except DC and Nyquist, which omit the factor 2. Convert with `20*log10(max(amplitude, 1e-6))` and clamp to `[-120,0]`.

- [ ] **Step 4: Verify and commit**

Run all tests; expected: five passing entries.

```bash
git add CMakeLists.txt include/spectrum/spectrum_frame.hpp include/spectrum/spectrum_analyser.hpp src/dsp/spectrum_analyser.cpp tests/spectrum_analyser_test.cpp
git commit -m "feat: produce calibrated overlapping spectrum frames"
```

### Task 6: Bounded transport and Math worker

**Files:**
- Create: `include/spectrum/audio_block.hpp`
- Create: `include/spectrum/spsc_queue.hpp`
- Create: `include/spectrum/math_worker.hpp`
- Create: `src/pipeline/math_worker.cpp`
- Create: `tests/pipeline_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: `AudioBlock` with fixed maximum 1024 float samples and stream metadata
- Produces: `SpscQueue<T, Capacity>::try_push`, `try_pop`, and `dropped`
- Produces: `MathWorker::start`, `request_stop`, `join`, and `try_pop_latest`

- [ ] **Step 1: Write queue and worker tests**

Assert FIFO order under capacity. Fill a capacity-2 queue, push a third value, and assert the newest two values remain and `dropped()==1`. Run a producer/consumer test for 100,000 increasing integers and assert values never move backward. Start `MathWorker`, enqueue generated 441 Hz PCM, wait with a 2-second deadline, assert a spectrum arrives near 441 Hz, then request stop and assert join completes.

- [ ] **Step 2: Register and verify failure**

Run the pipeline test alone; expected: missing transport types.

- [ ] **Step 3: Implement preallocated SPSC overwrite semantics**

Use `std::array<T, Capacity>`, cache-line-aligned atomic monotonic read/write counters, acquire/release ordering, and overwrite the oldest entry when `write-read == Capacity`. The producer advances read with compare-exchange before storing the newest item. Restrict `T` to nothrow copy-assignable or nothrow move-assignable values. No mutex, allocation, logging, or exception may occur in `try_push`.

Define `AudioBlock::capacity = 1024`, `std::array<float, capacity> samples`, `size`, `sample_rate`, and `sequence`. Do not place a `std::vector` in the audio queue.

- [ ] **Step 4: Implement the worker lifecycle**

The worker owns `std::jthread`, a `SpectrumAnalyser`, an input `SpscQueue<AudioBlock,8>`, and an output `SpscQueue<SpectrumFrame,3>`. Its loop drains PCM, pushes it into the analyser, publishes complete frames, and uses a condition variable only when the consumer side is empty. `enqueue` remains nonblocking and notifies after a successful push. `try_pop_latest` drains output and returns only the newest frame.

- [ ] **Step 5: Run ThreadSanitizer where supported and commit**

Run normal tests. On Clang or GCC, additionally configure `build-tsan` with `-fsanitize=thread -fno-omit-frame-pointer`, build, and run `pipeline_test`; expect no race report.

```bash
git add CMakeLists.txt include/spectrum/audio_block.hpp include/spectrum/spsc_queue.hpp include/spectrum/math_worker.hpp src/pipeline/math_worker.cpp tests/pipeline_test.cpp
git commit -m "feat: connect DSP stages with bounded transport"
```

### Task 7: Logarithmic display mapping

**Files:**
- Create: `include/spectrum/frequency_mapper.hpp`
- Create: `src/display/frequency_mapper.cpp`
- Create: `tests/frequency_mapper_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces: `build_line_points(const SpectrumFrame&, const PlotBounds&, int width, int height) -> std::vector<PlotPoint>`

- [ ] **Step 1: Write mapping tests**

Assert 20 Hz maps to x=0, 20 kHz maps to x=`width-1`, 200 Hz lies one logarithmic decade from 20 Hz, 0 dB maps to y=0, -120 dB maps to y=`height-1`, and sample rates below 40 kHz clamp the right edge to Nyquist. Build a synthetic narrow peak and assert each x coordinate has at most one point and the peak is retained when multiple FFT bins occupy one pixel.

- [ ] **Step 2: Register and confirm failure**

Run the mapper test; expected: missing mapping API.

- [ ] **Step 3: Implement pixel aggregation**

```cpp
struct PlotBounds { float min_hz{20}, max_hz{20000}, min_db{-120}, max_db{0}; };
struct PlotPoint { float x{}, y{}; };
std::vector<PlotPoint> build_line_points(const SpectrumFrame& frame,
                                         const PlotBounds& bounds,
                                         int width, int height);
```

Clamp maximum frequency to `min(bounds.max_hz, sample_rate/2)`. Map frequency using `(log10(f)-log10(min))/(log10(max)-log10(min))`. For each pixel column, retain the maximum dB of bins assigned to it; linearly interpolate empty columns between their nearest populated neighbors. Clamp dB before mapping y.

- [ ] **Step 4: Verify and commit**

Run all tests and expect seven passing entries.

```bash
git add CMakeLists.txt include/spectrum/frequency_mapper.hpp src/display/frequency_mapper.cpp tests/frequency_mapper_test.cpp
git commit -m "feat: map spectra onto a logarithmic line graph"
```

### Task 8: miniaudio capture and realtime WAV sources

**Files:**
- Create: `include/spectrum/audio_source.hpp`
- Create: `src/platform/miniaudio_impl.cpp`
- Create: `src/platform/miniaudio_context.hpp`
- Create: `src/platform/miniaudio_context.cpp`
- Create: `src/platform/capture_source.hpp`
- Create: `src/platform/capture_source.cpp`
- Create: `src/platform/wav_source.hpp`
- Create: `src/platform/wav_source.cpp`
- Create: `tests/wav_source_test.cpp`
- Create: `tests/fixtures/.gitkeep`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `AudioBlock`, `convert_interleaved_to_mono`, and nonblocking publish callback
- Produces: `AudioSource::start(PublishBlock)`, `request_stop`, `join`, and `format`
- Produces: `MiniaudioContext::capture_devices()` and concrete `CaptureSource`/`WavSource`

- [ ] **Step 1: Write a generated-WAV source test**

Have the test write a minimal temporary 16-bit stereo RIFF/WAVE containing 4410 frames at 44100 Hz, then construct `WavSource`. Collect callback timestamps and blocks until EOF. Assert reported metadata, mono conversion, monotonically increasing block sequences, exactly 4410 output samples, elapsed pacing between 80 and 500 ms, and clean join. Delete the temporary file through `std::filesystem::remove` at test end.

- [ ] **Step 2: Fetch and compile pinned miniaudio**

In `CMakeLists.txt`, include `cmake/Dependencies.cmake`, make miniaudio available, compile exactly one translation unit containing `#define MINIAUDIO_IMPLEMENTATION` followed by `#include <miniaudio.h>`, and expose `${miniaudio_SOURCE_DIR}` privately. Add the WAV source test and run it; expected: failure until adapters exist.

- [ ] **Step 3: Implement context and device selection**

`MiniaudioContext` owns `ma_context` through RAII and returns stable `{id,name,is_default}` device descriptions. `CaptureSource` accepts an optional exact device name or serialized ID, configures capture for the device's native sample rate and supported input format, and uses project PCM conversion in its callback. If miniaudio must provide float because a backend format is inaccessible, record `Float32` as source encoding and retain backend-reported native metadata for diagnostics.

- [ ] **Step 4: Implement WAV decoding and pacing**

`WavSource` owns `ma_decoder` and a `std::jthread`. Decode blocks of at most 1024 frames, convert them with project code, publish them, then pace against `steady_clock` using total frames emitted divided by sample rate. EOF requests normal application shutdown only after the final block is published. Invalid paths and decoders return descriptive startup errors before the thread begins.

- [ ] **Step 5: Verify without physical hardware and commit**

Run the WAV source and all core tests. Do not make automated tests depend on a capture device.

```bash
git add CMakeLists.txt include/spectrum/audio_source.hpp src/platform tests/wav_source_test.cpp tests/fixtures/.gitkeep
git commit -m "feat: add live capture and paced WAV sources"
```

### Task 9: SDL3 line-graph view

**Files:**
- Create: `src/display/sdl_spectrum_view.hpp`
- Create: `src/display/sdl_spectrum_view.cpp`
- Create: `tests/sdl_view_smoke_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `SpectrumFrame`, `PlotBounds`, and diagnostics counters
- Produces: `SdlSpectrumView::poll() -> bool` and `render(const SpectrumFrame*, const Diagnostics&)`

- [ ] **Step 1: Add a headless SDL smoke-test executable**

In `tests/sdl_view_smoke_test.cpp`, create a 640x360 hidden view, render a synthetic frame, process one event cycle, and exit zero. Register this executable as `display_smoke_test` with the CTest environment property `SDL_VIDEODRIVER=dummy` on platforms where SDL's dummy driver is available. Keep this behavior outside the public application CLI.

- [ ] **Step 2: Link SDL3 and verify the smoke test fails before view creation**

Fetch SDL3 3.4.10, link the app target to `SDL3::SDL3`, and keep `spectrum_core` free of SDL. Expected: application link or smoke test failure for the missing view.

- [ ] **Step 3: Implement RAII window and renderer**

Create a resizable 1000x600 window titled `Realtime Spectrum Analyser`. `poll()` drains SDL events and returns false for quit or window-close. `render()` queries current output size, clears to a dark neutral background, draws axes and decade grid lines, calls `build_line_points`, converts them to `SDL_FPoint`, and draws one high-contrast continuous line with `SDL_RenderLines`. Render the last valid frame when passed null. Surface SDL failures as startup/runtime result strings, not from destructors.

- [ ] **Step 4: Run the dummy-driver smoke test and commit**

Run: `SDL_VIDEODRIVER=dummy ctest --test-dir build -R display_smoke_test --output-on-failure`

Expected: pass and clean exit.

```bash
git add CMakeLists.txt src/display/sdl_spectrum_view.hpp src/display/sdl_spectrum_view.cpp tests/sdl_view_smoke_test.cpp
git commit -m "feat: render realtime logarithmic spectrum line"
```

### Task 10: Application orchestration and shutdown

**Files:**
- Create: `include/spectrum/diagnostics.hpp`
- Create: `src/app/application.hpp`
- Create: `src/app/application.cpp`
- Create: `src/main.cpp`
- Create: `tests/application_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: all source, worker, configuration, and display interfaces
- Produces: `run_application(const AppConfig&, ApplicationPorts&) -> int`

- [ ] **Step 1: Write orchestration tests with fakes**

Use a fake `AudioSource` and fake display port. Assert default configuration chooses capture, WAV configuration chooses WAV, source startup failure returns nonzero without starting the worker, window close requests source/worker stop and joins both, EOF drains the newest spectrum then exits, and diagnostics expose PCM/spectrum dropped counts. Avoid miniaudio and SDL in this test target.

- [ ] **Step 2: Register the failing application test**

Expected: compile failure for missing application interfaces.

- [ ] **Step 3: Implement ownership and ordered shutdown**

`Application` validates config, initializes context/source, starts `MathWorker`, starts the source with a callback that copies into fixed `AudioBlock`s, then runs the SDL loop on the calling thread. Each frame drains to the latest spectrum, renders, and sleeps only through SDL's event timing. Shutdown order is source request-stop, source join, worker request-stop, worker join, view destruction, then context destruction.

List-device mode prints ID, name, and default marker and exits before SDL initialization. Print one startup diagnostic line containing source format, sample rate, channels, FFT size, and hop size. Print dropped counts only when they change, from the main thread.

- [ ] **Step 4: Implement `main` and usage text**

Convert `argv[1..]` to `std::string_view`, call `parse_config`, print exact usage for `--wav PATH`, `--input-device ID_OR_NAME`, `--fft-size POWER_OF_TWO`, `--list-devices`, and `--help`, then return 2 for configuration errors and the application result otherwise. Catch exceptions only at this outer boundary and return 1 after printing the message.

- [ ] **Step 5: Verify and commit**

Run all automated tests and `./build/realtime-spectrum-analyser --help`; expect zero failures and usage output.

```bash
git add CMakeLists.txt include/spectrum/diagnostics.hpp src/app/application.hpp src/app/application.cpp src/main.cpp tests/application_test.cpp
git commit -m "feat: orchestrate realtime analyser lifecycle"
```

### Task 11: Portable scripts, documentation, and full verification

**Files:**
- Create: `scripts/setup`
- Create: `scripts/run`
- Create: `scripts/test`
- Modify: `README.md`
- Modify: `.env.example`

**Interfaces:**
- Consumes: complete application CLI and CMake targets
- Produces: stable setup, run, and verification commands

- [ ] **Step 1: Add portable shell entry points**

`scripts/setup` runs `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON`; `scripts/run` builds `realtime-spectrum-analyser` then executes it with `"$@"`; `scripts/test` configures, builds, and runs `ctest --test-dir build --output-on-failure`. Each script uses `#!/usr/bin/env sh` and `set -eu`, resolves the repository root relative to itself, and is executable.

- [ ] **Step 2: Document exact platform workflows**

Update README with purpose, architecture, dependency pins, Linux compiler/SDL backend prerequisites, macOS Xcode command-line tools, Windows Visual Studio 2022/CMake commands, setup/build/test commands, every CLI option, live-input default behavior, WAV realtime pacing, FFT constraints, internal float explanation, and manual smoke-test steps for each OS. State that no secrets or runtime state are required; keep `.env.example` explanatory and empty of variables.

- [ ] **Step 3: Run release and sanitizer verification**

Run:

```bash
./scripts/test
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-release --config Release
./build-release/realtime-spectrum-analyser --help
```

Expected: all tests pass, release build succeeds, and help exits zero. On Linux Clang/GCC, also run AddressSanitizer plus UndefinedBehaviorSanitizer against all tests and ThreadSanitizer against `pipeline_test`; expect no reports.

- [ ] **Step 4: Perform local manual smoke tests**

Run `--list-devices`, default capture, a selected capture device, one 44.1 kHz stereo 16-bit WAV, FFT sizes 256/4096/32768, window resizing, EOF shutdown, and close-button shutdown. Record unavailable operating-system smoke tests explicitly in the final handoff rather than claiming them.

- [ ] **Step 5: Commit the finished project documentation**

```bash
git add README.md .env.example scripts/setup scripts/run scripts/test
git commit -m "docs: add portable build and usage workflows"
```

## Final verification gate

Before calling the implementation complete, run `git status --short`, `./scripts/test`, the release build, and the applicable sanitizer builds from Task 11. Confirm that no generated build products are tracked, no real audio assets are committed, every acceptance criterion in the design spec has a passing automated test or a recorded manual smoke-test result, and the worktree contains only intentional changes.
