# Realtime Spectrum Analyser Design

## Purpose

Build a lightweight C++20 desktop application that displays the frequency
content of either live captured audio or a WAV file in real time. The project is
also an educational implementation of core digital signal processing: platform
libraries handle audio and graphics integration, while project code handles PCM
conversion, buffering, windowing, FFT calculation, spectral scaling, and graph
mapping.

The application must build on Windows, macOS, and Linux.

## Scope

The initial release provides:

- Live capture from the system default or a selected audio input device.
- Realtime-paced analysis of a selected WAV file.
- A logarithmic 20 Hz to 20 kHz line graph with a dBFS vertical scale.
- A configurable radix-2 FFT size from 256 through 32768 samples, defaulting to
  4096.
- A four-term Blackman-Harris window behind an extensible window interface.
- Normalized 32-bit floating-point PCM inside the application.
- Mono analysis produced by mixing stereo input channels.
- Command-line configuration and diagnostics.

Future configuration may add graph styles, stereo traces, window functions,
overlap settings, sample formats, sample rates, and bit depths. Those features
are not part of the initial release, but the interfaces must not prevent them.

## Dependencies and ownership

- miniaudio handles cross-platform capture, device enumeration, and WAV
  decoding. Project-owned adapters convert decoded or captured PCM into the
  normalized float format consumed by the pipeline.
- SDL3 handles the native window, input events, and graph rendering.
- CMake provides the cross-platform build.
- Project code owns the DSP pipeline and the radix-2 FFT implementation.

No third-party FFT library is used by the application. Tests use a simple
reference discrete Fourier transform for correctness comparisons.

## Architecture

The application is one executable with three concurrent stages:

```text
I/O thread -> bounded PCM queue -> Math thread -> latest-spectrum queue -> Display/main thread
```

### I/O stage

The I/O stage selects exactly one source mode:

- `--input-device [name-or-id]` captures from a device.
- `--wav <path>` decodes and paces a WAV file in real time.
- With neither option, the system default capture device is used.
- Supplying both source options is an error.
- A device-listing option enumerates capture devices without opening the graph.

WAV existence and format are validated only in WAV mode. Live capture never
requires a WAV file.

Incoming frames are converted to normalized 32-bit floats in the range
`[-1.0, 1.0]`. Stereo frames are mixed to mono for the initial display. Source
sample rate, source format, bit depth, and channel count remain stream metadata.
The audio callback only converts or copies samples, updates atomic counters, and
enqueues fixed-size blocks. It never allocates, blocks, logs, or throws.

### Math stage

The Math stage accumulates samples into overlapping analysis frames. The initial
overlap is 50 percent, so a new transform begins every `FFT size / 2` samples.
The overlap is an internal typed setting so it can become configurable later.

For each frame, the stage:

1. Removes DC offset by subtracting the frame mean.
2. Applies precomputed four-term Blackman-Harris coefficients.
3. Runs an in-place iterative radix-2 Cooley-Tukey FFT.
4. Retains bins from DC through Nyquist.
5. Corrects magnitudes for window coherent gain.
6. Converts magnitudes to dBFS and clamps the numerical floor to -120 dBFS.
7. Publishes an immutable spectrum frame containing magnitudes, FFT size,
   sample rate, and frequency-bin spacing.

The FFT size must be a power of two in the inclusive range 256 to 32768. Window
generation and FFT calculation have independent interfaces. The initial
`BlackmanHarrisWindow` can later be joined by Hann, Hamming, or rectangular
implementations without changing the FFT or pipeline.

### Display stage

SDL3 and its event loop run on the main thread. The display consumes the newest
complete spectrum frame and does not wait for analysis.

The horizontal axis uses logarithmic frequency mapping from 20 Hz to the lesser
of 20 kHz or the source Nyquist frequency. Linear FFT bins are aggregated or
interpolated into screen coordinates. The vertical axis initially spans -120 to
0 dBFS. The graph is a resizable line plot.

If no new spectrum is ready, the display retains the last valid frame. Display
configuration is represented by typed structures so later graph styles and a
settings UI do not require changes to the DSP stages.

## Queues and realtime behavior

Queues have fixed capacities and use preallocated storage. The I/O stage cannot
wait for the Math stage, and the Math stage cannot wait for rendering.

- A full PCM queue drops the oldest unprocessed block and increments a counter.
- A full spectrum queue replaces stale output with the newest complete frame.
- Queue depth is bounded, preventing unbounded memory growth and accumulating
  latency.

The initial implementation may use a carefully synchronized bounded queue if a
lock-free implementation would obscure correctness, provided the audio callback
uses only a nonblocking enqueue operation. Queue behavior is isolated behind an
interface so its implementation can be optimized without changing stages.

## Configuration

Initial configuration is supplied through command-line arguments and stored in
typed structures. It covers:

- WAV path or capture device selection.
- FFT size.
- Display frequency and dB bounds where exposed by the initial CLI.
- Device enumeration and diagnostic output.

All configuration is validated before worker threads start. Invalid FFT sizes,
conflicting source modes, unavailable devices, undecodable WAV files, and graph
ranges wholly above Nyquist produce clear errors.

## Lifecycle and errors

A shared stop signal coordinates shutdown. Window close, WAV end-of-file, or an
unrecoverable source error stops production, wakes waiting stages, joins worker
threads, and releases resources in a defined order.

Recoverable queue overflow increments diagnostic counters and favors recent
data. Values below the magnitude floor are clamped before logarithmic
conversion, preventing infinities and NaNs. Errors use explicit result values
or exceptions outside realtime callbacks.

Console output or a compact diagnostics overlay reports the source format, FFT
size, update rate, and dropped-frame counts.

## Testing

The DSP core is testable without SDL3, miniaudio, threads, audio hardware, or a
window. Automated tests cover:

- FFT-size validation and configuration bounds.
- Blackman-Harris coefficients, symmetry, and coherent gain.
- FFT results compared with a reference DFT for small inputs.
- Silence, DC, impulse, sine, and multi-tone inputs.
- Expected sine-wave frequency bins.
- Magnitude normalization and the dBFS floor.
- Supported PCM-to-float conversions and stereo downmixing.
- Logarithmic frequency-to-pixel mapping.
- Queue overflow, WAV end-of-file, realtime pacing, and clean shutdown.

An integration test feeds generated PCM through the I/O-to-Math-to-display-data
pipeline without opening a real window. Manual smoke tests cover capture, WAV
analysis, resizing, and shutdown on Windows, macOS, and Linux.

## Acceptance criteria

The initial release is complete when it:

- Launches without a WAV argument and analyzes the default capture device.
- Selects another available capture device through the CLI.
- Analyzes a selected WAV file at realtime speed.
- Displays a responsive logarithmic line graph over the audible range available
  below Nyquist.
- Accepts valid power-of-two FFT sizes from 256 through 32768.
- Uses normalized float PCM and the Blackman-Harris window.
- Runs continuously without unbounded memory growth or accumulating latency.
- Handles invalid configuration clearly and shuts down cleanly.
- Passes the documented automated tests and builds with CMake on Windows,
  macOS, and Linux.
