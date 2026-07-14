# Portable Thread Lifecycle Design

## Purpose

Make the realtime spectrum analyser build with the C++20 standard library
shipped with Apple Clang 14 on macOS Ventura while preserving the existing
three-stage concurrent pipeline on Windows, macOS, and Linux.

Apple's Ventura library accepts C++20 mode but does not provide
`std::jthread` or `std::stop_token`. The DSP, audio, display, queue, and public
application behavior do not otherwise need to change.

## Chosen approach

Replace the two uses of `std::jthread` with explicit `std::thread` lifecycle
management. Each threaded component will own an atomic stop flag. Starting a
component clears the flag and creates its thread; requesting a stop sets the
flag and wakes any condition-variable wait; joining waits for the native thread
when it is joinable. Destructors retain the existing request-stop-then-join
ordering.

This approach was selected instead of requiring a custom compiler/runtime or
raising the minimum macOS version. It uses standard facilities already
available in the supported Windows, Linux, and older Apple toolchains and adds
no external dependency.

## Components

### Math worker

`MathWorker` will replace its stop token with a private atomic stop flag. Its
worker loop will check that flag between queue operations. Its
condition-variable predicate will observe the same flag so a stop request wakes
an idle worker promptly rather than waiting for the polling timeout.

### WAV source

`WavSource` will use the same explicit stop flag. Realtime pacing waits will be
interruptible by that flag, so closing the application does not wait for a full
audio pacing interval. EOF behavior and PCM publication remain unchanged.

## Lifecycle invariants

- A component cannot start a second thread while its first thread is joinable.
- Every successfully started thread is joined before its owner is destroyed.
- Stop requests are idempotent and safe before, during, or after normal work.
- Starting after a previously joined run clears the old stop request.
- No stop or join operation occurs in the realtime audio callback.
- The three concurrent I/O, Math, and Display stages remain unchanged.

## Testing

Focused tests will cover prompt shutdown while the math worker is idle and
while the WAV source is pacing, plus destruction/join behavior already exposed
by their public interfaces. Tests will be written and observed failing before
production changes. The full existing test suite and release build will then
run on Linux.

The compatibility acceptance test on the Mac is a clean configure/build using
Apple Clang 14, followed by the project test script and a WAV launch. Because
the server cannot execute the Mac toolchain, the user will run those final
commands after pulling the committed change.

## Non-goals

This change will not alter FFT calculations, windowing, overlap, queues, graph
rendering, audio formats, input selection, latency configuration, or the C++20
language setting. It will not introduce a project-specific general-purpose
cancellation framework.
