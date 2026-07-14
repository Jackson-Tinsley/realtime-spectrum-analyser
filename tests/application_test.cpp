// Copyright (C) 2026 Jackson Steele Tinsley
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/application.hpp"

#include <cassert>
#include <memory>
#include <sstream>
#include <utility>

namespace {

struct SourceState {
    bool started{};
    bool stopped{};
    bool joined{};
    bool fail_start{};
};

class FakeSource final : public spectrum::AudioSource {
public:
    explicit FakeSource(std::shared_ptr<SourceState> state)
        : state_(std::move(state)) {}

    std::optional<std::string> start(spectrum::PublishBlock publish) override {
        state_->started = true;
        if (state_->fail_start) {
            return "injected source failure";
        }
        for (std::uint64_t sequence = 0; sequence < 4; ++sequence) {
            spectrum::AudioBlock block;
            block.size = block.capacity;
            block.sample_rate = 44100;
            block.sequence = sequence;
            publish(block);
        }
        finished_ = true;
        return std::nullopt;
    }

    void request_stop() noexcept override { state_->stopped = true; }
    void join() override { state_->joined = true; }
    spectrum::AudioFormat format() const noexcept override {
        return {44100, 1, spectrum::SampleEncoding::Float32};
    }
    bool finished() const noexcept override { return finished_; }

private:
    std::shared_ptr<SourceState> state_;
    bool finished_{};
};

struct ViewState {
    int polls{};
    int renders{};
    bool rendered_spectrum{};
    bool close_immediately{};
};

class FakeView final : public spectrum::SpectrumView {
public:
    explicit FakeView(std::shared_ptr<ViewState> state)
        : state_(std::move(state)) {}
    bool poll() override {
        ++state_->polls;
        return !(state_->close_immediately && state_->polls > 1);
    }
    std::optional<std::string> render(
        const spectrum::SpectrumFrame* frame,
        const spectrum::Diagnostics&) override {
        ++state_->renders;
        state_->rendered_spectrum |= frame != nullptr;
        return std::nullopt;
    }

private:
    std::shared_ptr<ViewState> state_;
};

}  // namespace

int main() {
    using namespace spectrum;

    {
        auto source_state = std::make_shared<SourceState>();
        auto view_state = std::make_shared<ViewState>();
        SourceMode selected_mode = SourceMode::Wav;
        std::ostringstream output;
        std::ostringstream errors;
        ApplicationPorts ports{
            [&](const AppConfig& config) {
                selected_mode = config.source_mode;
                return std::make_unique<FakeSource>(source_state);
            },
            [&] { return std::make_unique<FakeView>(view_state); },
            [&](std::ostream&) {}, output, errors};
        const AppConfig config;
        assert(run_application(config, ports) == 0);
        assert(selected_mode == SourceMode::DefaultCapture);
        assert(source_state->started && source_state->stopped &&
               source_state->joined);
        assert(view_state->rendered_spectrum);
    }

    {
        auto source_state = std::make_shared<SourceState>();
        source_state->fail_start = true;
        auto view_state = std::make_shared<ViewState>();
        std::ostringstream output;
        std::ostringstream errors;
        ApplicationPorts ports{
            [&](const AppConfig&) {
                return std::make_unique<FakeSource>(source_state);
            },
            [&] { return std::make_unique<FakeView>(view_state); },
            [&](std::ostream&) {}, output, errors};
        assert(run_application(AppConfig{}, ports) != 0);
        assert(source_state->started);
        assert(source_state->stopped && source_state->joined);
        assert(errors.str().find("injected source failure") != std::string::npos);
    }

    {
        bool listed = false;
        std::ostringstream output;
        std::ostringstream errors;
        ApplicationPorts ports{
            [](const AppConfig&) -> std::unique_ptr<AudioSource> {
                assert(false);
                return nullptr;
            },
            []() -> std::unique_ptr<SpectrumView> {
                assert(false);
                return nullptr;
            },
            [&](std::ostream&) { listed = true; }, output, errors};
        AppConfig config;
        config.list_devices = true;
        assert(run_application(config, ports) == 0);
        assert(listed);
    }
}
