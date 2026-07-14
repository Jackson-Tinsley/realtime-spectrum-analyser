// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/application.hpp"

#include "spectrum/math_worker.hpp"

#include <chrono>
#include <ostream>
#include <thread>

namespace spectrum {

int run_application(const AppConfig& config, ApplicationPorts& ports) {
    if (config.list_devices) {
        ports.list_devices(ports.output);
        return 0;
    }

    auto source = ports.make_source(config);
    auto view = ports.make_view();
    const auto source_format = source->format();
    MathWorker worker{source_format.sample_rate, config.fft_size};
    worker.start();

    const auto start_error = source->start(
        [&worker](const AudioBlock& block) {
            static_cast<void>(worker.enqueue(block));
        });
    if (start_error.has_value()) {
        ports.errors << *start_error << '\n';
        source->request_stop();
        source->join();
        worker.request_stop();
        worker.join();
        return 1;
    }

    const auto format = source->format();
    ports.output << "source: " << format.sample_rate << " Hz, "
                 << format.channels << " channel(s), FFT " << config.fft_size
                 << ", hop " << config.fft_size / 2 << '\n';

    SpectrumFrame latest;
    bool have_spectrum = false;
    Diagnostics previous_diagnostics;
    int result = 0;
    while (view->poll()) {
        if (worker.try_pop_latest(latest)) {
            have_spectrum = true;
        }
        const Diagnostics diagnostics{worker.dropped_audio_blocks(),
                                      worker.dropped_spectrum_frames()};
        if (const auto error = view->render(have_spectrum ? &latest : nullptr,
                                            diagnostics)) {
            ports.errors << *error << '\n';
            result = 1;
            break;
        }
        if (diagnostics.dropped_audio_blocks !=
                previous_diagnostics.dropped_audio_blocks ||
            diagnostics.dropped_spectrum_frames !=
                previous_diagnostics.dropped_spectrum_frames) {
            ports.output << "dropped audio blocks: "
                         << diagnostics.dropped_audio_blocks
                         << ", spectrum frames: "
                         << diagnostics.dropped_spectrum_frames << '\n';
            previous_diagnostics = diagnostics;
        }
        if (source->finished() && worker.idle()) {
            if (worker.try_pop_latest(latest)) {
                static_cast<void>(view->render(&latest, diagnostics));
            }
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{8});
    }

    source->request_stop();
    source->join();
    worker.request_stop();
    worker.join();
    return result;
}

}  // namespace spectrum
