# Changelog

All notable changes to this project will be documented in this file.

## [0.1.0] - 2026-07-14

Initial public release.

### Added

- Three-stage realtime pipeline for audio input, FFT analysis, and display.
- Live capture from the default or a selected audio input device.
- Realtime analysis of WAV files without requiring an input device.
- Normalized 32-bit floating-point PCM with mono downmixing.
- Configurable radix-2 FFT sizes from 256 through 32768 samples.
- Four-term Blackman-Harris windowing with 50 percent overlap.
- Logarithmic 20 Hz to 20 kHz line graph with a -120 to 0 dBFS range.
- Bounded lock-free queues that discard stale work to control latency.
- Linux x86_64 and universal macOS release archives.
- Automated Linux, macOS, and Windows builds, tests, and packaging checks.

### Known limitations

- The display and FFT settings cannot be changed at runtime.
- WAV playback cannot be paused, rewound, or seeked.
- Release executables are unsigned and are distributed without installers.
- Windows is automatically built and tested, but a prebuilt archive is deferred
  until the application is manually validated on Windows hardware.
