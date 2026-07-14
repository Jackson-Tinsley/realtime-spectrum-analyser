# Portable Thread Lifecycle Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace unavailable `std::jthread` and `std::stop_token` usage with explicit, promptly stoppable `std::thread` lifecycles that build with Apple Clang 14.

**Architecture:** `MathWorker` and `WavSource` each own a `std::thread` plus an atomic stop flag. Stop requests set the flag and notify the component's condition variable; destructors retain request-stop-then-join ordering. The audio callback, DSP, queues, and three-stage pipeline remain unchanged.

**Tech Stack:** C++20, CMake/CTest, `std::thread`, `std::atomic<bool>`, `std::condition_variable_any`, `std::condition_variable`, miniaudio

## Global Constraints

- Build with the C++20 standard library shipped with Apple Clang 14 on macOS Ventura.
- Preserve Windows, macOS, and Linux portability without a custom compiler runtime.
- Preserve the three-stage I/O, Math, and Display pipeline.
- Do not allocate, block, log, or throw in the realtime audio callback.
- Do not alter FFT calculations, windowing, overlap, queues, graph rendering, audio formats, input selection, or latency configuration.
- Keep stop flags dedicated to shutdown; do not introduce pause, seek, or rewind commands.
- Every successfully started thread must be joined before its owner is destroyed.

---

### Task 1: Portable Math worker lifecycle

**Files:**
- Create: `tests/portable_thread_api_test.cmake`
- Modify: `CMakeLists.txt`
- Modify: `include/spectrum/math_worker.hpp`
- Modify: `src/pipeline/math_worker.cpp`
- Test: `tests/pipeline_test.cpp`

**Interfaces:**
- Consumes: Existing `MathWorker::start()`, `request_stop() noexcept`, and `join()` public API.
- Produces: `MathWorker::run()` with no stop-token parameter, private `std::thread thread_`, and private `std::atomic<bool> stop_requested_`.

- [ ] **Step 1: Add a failing Apple Clang 14 compatibility contract**

Create `tests/portable_thread_api_test.cmake`:

```cmake
if(NOT DEFINED SOURCE_FILES)
    message(FATAL_ERROR "SOURCE_FILES is required")
endif()

string(REPLACE "|" ";" source_files "${SOURCE_FILES}")
foreach(source_file IN LISTS source_files)
    file(READ "${source_file}" source_text)
    foreach(forbidden IN ITEMS "std::jthread" "std::stop_token")
        string(FIND "${source_text}" "${forbidden}" position)
        if(NOT position EQUAL -1)
            message(FATAL_ERROR "${source_file} uses unavailable API: ${forbidden}")
        endif()
    endforeach()
endforeach()
```

Register the Math worker contract inside `if(BUILD_TESTING)` in `CMakeLists.txt`:

```cmake
add_test(
    NAME portable_math_thread_api_test
    COMMAND ${CMAKE_COMMAND}
            -DSOURCE_FILES=${CMAKE_CURRENT_SOURCE_DIR}/include/spectrum/math_worker.hpp|${CMAKE_CURRENT_SOURCE_DIR}/src/pipeline/math_worker.cpp
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/portable_thread_api_test.cmake
)
```

- [ ] **Step 2: Run the contract and verify it fails for the missing Mac API**

Run:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
ctest --test-dir build -R portable_math_thread_api_test --output-on-failure
```

Expected: FAIL containing `math_worker.hpp uses unavailable API: std::jthread`.

- [ ] **Step 3: Implement explicit Math worker stop and join behavior**

In `include/spectrum/math_worker.hpp`, change the private run signature and thread state to:

```cpp
private:
    void run();

    SpectrumAnalyser analyser_;
    SpscQueue<AudioBlock, 8> input_;
    SpscQueue<SpectrumFrame, 3> output_;
    std::atomic<std::uint64_t> accepted_blocks_{};
    std::atomic<std::uint64_t> processed_blocks_{};
    std::atomic<bool> stop_requested_{false};
    std::mutex wake_mutex_;
    std::condition_variable_any wake_condition_;
    std::thread thread_;
```

In `src/pipeline/math_worker.cpp`, implement the lifecycle as:

```cpp
void MathWorker::start() {
    if (thread_.joinable()) {
        throw std::logic_error{"Math worker is already running"};
    }
    stop_requested_.store(false, std::memory_order_release);
    thread_ = std::thread{[this] { run(); }};
}

void MathWorker::request_stop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
    wake_condition_.notify_all();
}
```

Change `run` and its wait to:

```cpp
void MathWorker::run() {
    AudioBlock block;
    while (!stop_requested_.load(std::memory_order_acquire)) {
        if (input_.try_pop(block)) {
            analyser_.push(
                std::span<const float>{block.samples.data(), block.size},
                [this](const SpectrumFrame& frame) {
                    auto copy = frame;
                    static_cast<void>(output_.try_push(std::move(copy)));
                });
            processed_blocks_.fetch_add(1, std::memory_order_release);
            continue;
        }

        std::unique_lock lock{wake_mutex_};
        wake_condition_.wait_for(
            lock, std::chrono::milliseconds{5},
            [this] { return stop_requested_.load(std::memory_order_acquire); });
    }
}
```

Keep `join()` and the destructor's request-stop-then-join ordering unchanged.

- [ ] **Step 4: Run the portability and Math worker behavior tests**

Run:

```bash
cmake --build build --target pipeline_test
ctest --test-dir build -R 'portable_math_thread_api_test|pipeline_test' --output-on-failure
```

Expected: 2/2 tests pass.

- [ ] **Step 5: Commit the Math worker change**

```bash
git add CMakeLists.txt tests/portable_thread_api_test.cmake \
    include/spectrum/math_worker.hpp src/pipeline/math_worker.cpp
git commit -m "fix: make math worker threading portable"
```

---

### Task 2: Interruptible portable WAV lifecycle

**Files:**
- Modify: `CMakeLists.txt`
- Modify: `src/platform/wav_source.hpp`
- Modify: `src/platform/wav_source.cpp`
- Modify: `tests/wav_source_test.cpp`
- Test: `tests/portable_thread_api_test.cmake`

**Interfaces:**
- Consumes: Existing `WavSource::start(PublishBlock)`, `request_stop() noexcept`, `join()`, and `finished()` API.
- Produces: `WavSource::run(PublishBlock)` with no stop-token parameter, private `std::thread thread_`, atomic stop flag, mutex, and condition variable.

- [ ] **Step 1: Add failing portability and prompt-stop tests**

Register a source and header compatibility contract in `CMakeLists.txt`:

```cmake
add_test(
    NAME portable_wav_thread_api_test
    COMMAND ${CMAKE_COMMAND}
            -DSOURCE_FILES=${CMAKE_CURRENT_SOURCE_DIR}/src/platform/wav_source.hpp|${CMAKE_CURRENT_SOURCE_DIR}/src/platform/wav_source.cpp
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/portable_thread_api_test.cmake
)
```

Refactor the WAV fixture helper in `tests/wav_source_test.cpp` to accept a name,
sample rate, and frame count while retaining the existing stereo signed-16
content:

```cpp
std::filesystem::path write_test_wav(const std::string_view name,
                                     const std::uint32_t sample_rate,
                                     const std::uint32_t frames) {
    constexpr std::uint16_t channels = 2;
    constexpr std::uint16_t bits = 16;
    const auto data_bytes = frames * channels * (bits / 8);
    const auto path = std::filesystem::temp_directory_path() / name;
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
```

Change the existing fixture call to:

```cpp
const auto path = write_test_wav(
    "realtime-spectrum-analyser-test.wav", 44100, 4410);
```

Add a second test block after the existing decode/pacing assertions. It creates
enough 1 kHz audio that the first pacing sleep is about one second, waits until
the first block is published, requests stop, and requires join to return
promptly:

```cpp
const auto slow_path = write_test_wav(
    "realtime-spectrum-analyser-stop-test.wav", 1000,
    static_cast<std::uint32_t>(AudioBlock::capacity * 2));
{
    WavSource slow_source{slow_path.string()};
    std::mutex published_mutex;
    std::condition_variable published_condition;
    bool published = false;
    const auto error = slow_source.start([&](const AudioBlock&) {
        {
            std::scoped_lock lock{published_mutex};
            published = true;
        }
        published_condition.notify_one();
    });
    assert(!error.has_value());
    {
        std::unique_lock lock{published_mutex};
        assert(published_condition.wait_for(
            lock, std::chrono::seconds{2}, [&] { return published; }));
    }
    const auto stop_started = std::chrono::steady_clock::now();
    slow_source.request_stop();
    slow_source.join();
    const auto stop_elapsed = std::chrono::steady_clock::now() - stop_started;
    assert(stop_elapsed < std::chrono::milliseconds{250});
    assert(slow_source.finished());
}
std::filesystem::remove(slow_path);
```

Add `<condition_variable>` and `<string_view>` includes.

- [ ] **Step 2: Run both new tests and verify the expected failures**

Run:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build --target wav_source_test
ctest --test-dir build -R 'portable_wav_thread_api_test|wav_source_test' --output-on-failure
```

Expected: the portability contract fails on `std::jthread`; the WAV test fails
the 250 ms prompt-stop assertion after the existing uninterruptible pacing
sleep.

- [ ] **Step 3: Implement explicit WAV stop state and interruptible pacing**

In `src/platform/wav_source.hpp`, add `<condition_variable>` and `<mutex>`,
change `run`, and replace the thread state with:

```cpp
private:
    void run(PublishBlock publish);

    std::string path_;
    ma_decoder decoder_{};
    AudioFormat format_{};
    ma_format native_format_{ma_format_unknown};
    std::thread thread_;
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> finished_{false};
    std::mutex stop_mutex_;
    std::condition_variable stop_condition_;
```

In `src/platform/wav_source.cpp`, implement start and stop as:

```cpp
std::optional<std::string> WavSource::start(PublishBlock publish) {
    if (thread_.joinable()) {
        return "WAV source is already running";
    }
    stop_requested_.store(false, std::memory_order_release);
    finished_.store(false, std::memory_order_release);
    thread_ = std::thread{
        [this, publish = std::move(publish)]() mutable {
            run(std::move(publish));
        }};
    return std::nullopt;
}

void WavSource::request_stop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
    stop_condition_.notify_all();
}
```

Change the run signature and loop condition:

```cpp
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
```

Keep decoder ownership and destructor ordering unchanged.

- [ ] **Step 4: Run WAV portability, pacing, and stop tests**

Run:

```bash
cmake --build build --target wav_source_test
ctest --test-dir build -R 'portable_wav_thread_api_test|wav_source_test' --output-on-failure
```

Expected: 2/2 tests pass, including the existing real-time pacing bounds and
the new stop latency bound.

- [ ] **Step 5: Commit the WAV source change**

```bash
git add CMakeLists.txt src/platform/wav_source.hpp src/platform/wav_source.cpp \
    tests/wav_source_test.cpp
git commit -m "fix: make WAV source threading portable"
```

---

### Task 3: Documentation and full verification

**Files:**
- Modify: `README.md`
- Test: all CTest targets

**Interfaces:**
- Consumes: Portable Math worker and WAV source from Tasks 1 and 2.
- Produces: Documented Apple Clang 14 build floor and verified Linux release/debug builds ready for Mac acceptance testing.

- [ ] **Step 1: Document the tested compatibility intent**

Replace the macOS compiler requirement in `README.md` with:

```markdown
- A C++20 compiler: Visual Studio 2022, Apple Clang 14 or newer, GCC, or Clang
```

Retain the existing `xcode-select --install` instructions.

- [ ] **Step 2: Verify source portability contracts contain no forbidden APIs**

Run:

```bash
rg -n 'std::jthread|std::stop_token' include src
```

Expected: no matches and exit status 1.

- [ ] **Step 3: Run the complete debug test workflow**

Run:

```bash
./scripts/test
```

Expected: all CTest tests pass with zero failures.

- [ ] **Step 4: Run a clean release build and CLI smoke test**

Run:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-release --target realtime-spectrum-analyser
./build-release/realtime-spectrum-analyser --help
```

Expected: release build exits 0 and help lists `--wav`, `--input-device`,
`--fft-size`, `--list-devices`, and `--help`.

- [ ] **Step 5: Commit documentation**

```bash
git add README.md
git commit -m "docs: record Apple Clang 14 compatibility"
```

- [ ] **Step 6: Review final scope and history**

Run:

```bash
git status --short
git log --oneline -5
git diff main...HEAD --check
```

Expected: clean status, three focused implementation commits after the plan
commit, and no whitespace errors.

- [ ] **Step 7: Perform Mac acceptance testing after integration**

On the Mac clone:

```bash
cd "$HOME/projects/realtime-spectrum-analyser"
git pull
cmake --fresh -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./scripts/run --wav "$HOME/Music/audiocheck.net_pinknoise.wav"
```

Expected: Apple Clang 14 compiles without `jthread` or `stop_token` errors, all
tests pass, and the native SDL graph opens and advances with the WAV file.
