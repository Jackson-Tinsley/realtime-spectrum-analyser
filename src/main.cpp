// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/application.hpp"
#include "display/sdl_spectrum_view.hpp"
#include "platform/capture_source.hpp"
#include "platform/miniaudio_context.hpp"
#include "platform/wav_source.hpp"
#include "spectrum/config.hpp"

#include <exception>
#include <iostream>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace {

void print_usage(std::ostream& output) {
    output << "Usage: realtime-spectrum-analyser [options]\n"
              "  --wav PATH                 Analyze a WAV file in real time\n"
              "  --input-device ID_OR_NAME  Capture from a selected device\n"
              "  --fft-size POWER_OF_TWO    FFT size from 256 to 32768\n"
              "  --list-devices             List capture devices and exit\n"
              "  --help                     Show this help\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        std::vector<std::string_view> arguments;
        arguments.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
        for (int index = 1; index < argc; ++index) {
            arguments.emplace_back(argv[index]);
        }
        const auto parsed = spectrum::parse_config(arguments);
        if (parsed.error.has_value()) {
            std::cerr << *parsed.error << '\n';
            print_usage(std::cerr);
            return 2;
        }
        if (parsed.config.show_help) {
            print_usage(std::cout);
            return 0;
        }

        spectrum::MiniaudioContext context;
        spectrum::ApplicationPorts ports{
            [&context](const spectrum::AppConfig& config)
                -> std::unique_ptr<spectrum::AudioSource> {
                if (config.source_mode == spectrum::SourceMode::Wav) {
                    return std::make_unique<spectrum::WavSource>(config.wav_path);
                }
                return std::make_unique<spectrum::CaptureSource>(
                    context, config.input_device);
            },
            [] { return std::make_unique<spectrum::SdlSpectrumView>(); },
            [&context](std::ostream& output) {
                for (const auto& device : context.capture_devices()) {
                    output << device.id << "\t" << device.name;
                    if (device.is_default) {
                        output << "\t(default)";
                    }
                    output << '\n';
                }
            },
            std::cout,
            std::cerr};
        return spectrum::run_application(parsed.config, ports);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
