# Realtime Spectrum Analyser

A lightweight C++20 desktop application that displays the frequency content of
a live audio input or WAV file in real time. It targets Windows, macOS, and
Linux.

The application deliberately implements its DSP core rather than hiding it in
an FFT library. Project code performs PCM normalization, mono downmixing,
Blackman-Harris windowing, radix-2 FFT calculation, dBFS calibration, overlap,
and logarithmic graph mapping. miniaudio 0.11.25 handles audio devices and WAV
decoding; SDL 3.4.10 handles the native window and line renderer.

## Download and run

Download the archive for your operating system from the GitHub release's
**Assets** section. The `v0.1.0` executables are unsigned, so the operating
system may ask you to confirm that you trust the application.

On 64-bit Linux, extract the archive and launch from a terminal:

```bash
mkdir realtime-spectrum-analyser-0.1.0
tar -xzf realtime-spectrum-analyser-0.1.0-Linux-x86_64.tar.gz \
    -C realtime-spectrum-analyser-0.1.0
cd realtime-spectrum-analyser-0.1.0
./realtime-spectrum-analyser --help
```

The Linux build requires a glibc-based desktop with X11 or Wayland and an ALSA
or PulseAudio-compatible input. It is built on Ubuntu 22.04 for compatibility
with that release and newer distributions.

On macOS 13 or newer, extract the universal Intel/Apple Silicon archive:

```bash
mkdir realtime-spectrum-analyser-0.1.0
tar -xzf realtime-spectrum-analyser-0.1.0-Darwin-universal.tar.gz \
    -C realtime-spectrum-analyser-0.1.0
cd realtime-spectrum-analyser-0.1.0
./realtime-spectrum-analyser --help
```

Because the executable is not signed or notarized, macOS may block its first
launch. If it does, use **System Settings > Privacy & Security > Open Anyway**
after attempting to launch it.

On 64-bit Windows, open PowerShell in the download directory and run:

```powershell
Expand-Archive .\realtime-spectrum-analyser-0.1.0-Windows-AMD64.zip `
    -DestinationPath .\realtime-spectrum-analyser-0.1.0
cd .\realtime-spectrum-analyser-0.1.0
.\realtime-spectrum-analyser.exe --help
```

Windows SmartScreen may warn about the unsigned executable. The Windows build
is compiled and tested automatically, but `v0.1.0` has not been manually tested
on Windows hardware.

## Pipeline

```text
I/O callback/thread -> bounded PCM queue -> Math thread -> bounded spectrum queue -> SDL main thread
```

All internal samples are normalized 32-bit floats. The audio callback uses
fixed-size stack storage, never waits for another stage, and never allocates.
Both queues have fixed capacities and discard stale work rather than allowing
latency or memory use to grow indefinitely.

## Build requirements

- CMake 3.24 or newer
- A C++20 compiler: Visual Studio 2022, Apple Clang 14 or newer, GCC, or Clang
- Git for the pinned CMake dependency downloads

Linux additionally needs desktop development headers used to compile SDL3. On
Arch Linux with X11:

```bash
sudo pacman -S --needed base-devel cmake git libx11 libxext libxrandr libxcursor libxi libxfixes
```

Other Linux distributions should install SDL3's documented X11 or Wayland
build prerequisites and their normal compiler/CMake packages.

On macOS, install Xcode command-line tools:

```bash
xcode-select --install
```

On Windows, install Visual Studio 2022 with the Desktop development with C++
workload, plus CMake and Git.

## Build and test

On Linux or macOS:

```bash
./scripts/setup
./scripts/test
```

The first configure downloads the pinned miniaudio and SDL3 sources. To run
with the default capture device:

```bash
./scripts/run
```

On Windows from a Developer PowerShell:

```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\realtime-spectrum-analyser.exe --help
```

To generate a release archive after a successful Release build:

```bash
cpack --config build/CPackConfig.cmake -C Release -B dist
```

The archive is written to `dist/` and includes the executable, README, GPL
license, and third-party notices.

## Usage

```text
realtime-spectrum-analyser [options]
  --wav PATH                 Analyze a WAV file in real time
  --input-device ID_OR_NAME  Capture from a selected device
  --fft-size POWER_OF_TWO    FFT size from 256 to 32768
  --list-devices             List capture devices and exit
  --help                     Show help
```

With no source option, the application captures from the system default input.
`--wav` and `--input-device` are mutually exclusive. WAV frames are paced at
their recorded sample rate, so the graph advances in real time rather than
processing the entire file immediately.

The FFT defaults to 4096 samples and accepts powers of two from 256 through
32768. Larger transforms provide finer frequency-bin spacing but require a
longer observation window. Every transform uses a four-term Blackman-Harris
window and 50 percent overlap. The initial graph is a line from 20 Hz to the
lesser of 20 kHz or Nyquist, with a -120 to 0 dBFS vertical range.

## Why normalized float PCM?

Audio sources may store signed 16-, 24-, or 32-bit integers or 32-bit floats.
The I/O stage converts them to one internal range: -1 is negative full scale, 0
is silence, and +1 is positive full scale. Window multiplication, channel
mixing, and FFT butterflies can then use one representation without repeated
format branches or integer rounding. This conversion is tiny compared with the
latency imposed by the FFT observation window.

## Current limitations

- The display is a fixed logarithmic line graph; there are no runtime display
  controls yet.
- FFT size is configured on the command line and cannot be changed while the
  application is running.
- WAV input is analysed in real time but cannot yet be paused, rewound, or
  seeked.
- Live capture uses the default or explicitly selected input device; device
  selection is not available inside the display window.
- Release archives are unsigned and do not include native installers.

## Manual smoke tests

For each supported operating system:

1. Run `--list-devices` and confirm the expected capture device appears.
2. Launch with no arguments and confirm the default microphone changes the
   graph.
3. Launch with `--input-device ID_OR_NAME` and confirm the selected device.
4. Analyze a 44.1 kHz stereo 16-bit WAV and confirm realtime pacing and EOF
   shutdown.
5. Try FFT sizes 256, 4096, and 32768.
6. Resize the window and confirm the graph follows the new dimensions.
7. Close the window and confirm the process exits cleanly.

## Runtime data and transfer

The application requires no secrets, environment file, database, or persistent
runtime state. Keep large or generated audio files outside this repository. Use
Git clone, push, and fetch for normal source transfer.

## License

Copyright (C) 2026 Jackson Steele Tinsley

This project is free software licensed under the GNU General Public License,
version 3 or (at your option) any later version. See [LICENSE](LICENSE) for the
complete license terms. SDL3 and miniaudio retain their own licenses; see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
