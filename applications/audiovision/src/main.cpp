// AudioVision application entry point.
//
// Current scope: version, audio device discovery, and a UI snapshot (M06).
// Playback, the UI and project handling come in later milestones.

#include "av/audio/DeviceManager.hpp"
#include "av/core/Log.hpp"
#include "av/core/Version.hpp"
#include "av/mixer/Mixer.hpp"
#include "av/mixer/MixerView.hpp"
#include "av/ui/Layout.hpp"
#include "av/ui/Png.hpp"
#include "av/ui/Ui.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

void print_version() {
    const auto version = av::core::version();
    std::printf("%.*s %d.%d.%d\n", static_cast<int>(av::core::product_name().size()),
                av::core::product_name().data(), version.major, version.minor, version.patch);
}

int list_devices() {
    av::audio::DeviceManager manager;
    for (auto& backend : av::audio::create_platform_backends()) {
        manager.add_backend(std::move(backend));
    }

    const auto devices = manager.enumerate();
    if (devices.empty()) {
        std::printf("No audio devices found.\n");
        return 0;
    }
    for (const auto& device : devices) {
        std::printf("[%s] %s%s\n", device.backend.c_str(), device.id.c_str(),
                    device.is_default ? " (default)" : "");
        std::printf("    %s\n", device.name.c_str());
        std::printf("    output channels: %u, input channels: %u\n",
                    static_cast<unsigned>(device.max_output_channels),
                    static_cast<unsigned>(device.max_input_channels));
    }
    return 0;
}

// Renders a demo screen with the M06 widgets and writes it as a PNG. Used for visual checks.
int ui_snapshot(const char* path) {
    av::ui::Ui ui(640.0f, 360.0f);
    av::ui::Panel& root = ui.root();
    root.bounds = av::ui::Rect{0.0f, 0.0f, 640.0f, 360.0f};

    auto title = std::make_unique<av::ui::Label>("AUDIOVISION", 2);
    auto play = std::make_unique<av::ui::Button>("PLAY");
    auto volume_label = std::make_unique<av::ui::Label>("VOLUME");
    auto slider = std::make_unique<av::ui::Slider>();
    slider->set_value(0.6f);
    auto monitor_label = std::make_unique<av::ui::Label>("MONITOR");
    auto toggle = std::make_unique<av::ui::Toggle>();
    toggle->set_on(true);
    auto level_label = std::make_unique<av::ui::Label>("LEVEL");
    auto meter = std::make_unique<av::ui::Meter>();
    meter->set_level(0.5f);
    auto meter_quiet = std::make_unique<av::ui::Meter>();
    meter_quiet->set_level(0.03f);
    auto meter_hot = std::make_unique<av::ui::Meter>();
    meter_hot->set_level(0.95f);

    root.add_child(std::move(title));
    root.add_child(std::move(play));
    root.add_child(std::move(volume_label));
    root.add_child(std::move(slider));
    root.add_child(std::move(monitor_label));
    root.add_child(std::move(toggle));
    root.add_child(std::move(level_label));
    root.add_child(std::move(meter));
    root.add_child(std::move(meter_quiet));
    root.add_child(std::move(meter_hot));
    av::ui::layout_column(root, 24.0f, 10.0f);

    av::ui::Canvas canvas(640, 360);
    ui.render(canvas, av::ui::Theme{});
    const auto status = av::ui::write_png(path, canvas);
    if (!status.ok()) {
        std::printf("Cannot write %s: %s\n", path, status.error().message.c_str());
        return 1;
    }
    std::printf("Wrote UI snapshot to %s\n", path);
    return 0;
}

} // namespace

// Renders a four-strip mixer with a test signal on each strip, so the meters show levels.
int mixer_snapshot(const char* path) {
    auto created = av::mixer::Mixer::create(48000, 4, 1, 512);
    if (!created.ok()) {
        return 1;
    }
    auto mixer = std::move(created).value();
    (void)mixer->set_strip_gain(0, 1.0f);
    (void)mixer->set_strip_pan(1, -0.5f);
    (void)mixer->set_strip_gain(2, 0.6f);
    (void)mixer->set_strip_mute(3, true);
    (void)mixer->set_strip_group(1, 0);
    (void)mixer->set_group_gain(0, 0.8f);
    (void)mixer->set_master_gain(0.9f);

    // Strips 0..2 get a sine at different levels. Strip 3 is muted, so its meter stays at zero.
    std::vector<float> tone(512);
    const float amplitudes[4] = {0.9f, 0.5f, 0.3f, 0.8f};
    std::vector<std::vector<float>> inputs(4, std::vector<float>(512));
    std::vector<av::audio::ConstAudioBufferView> views;
    std::vector<float> out(512 * 2);
    for (std::size_t s = 0; s < 4; ++s) {
        for (std::size_t f = 0; f < 512; ++f) {
            inputs[s][f] =
                amplitudes[s] * std::sin(2.0f * 3.14159265f * 220.0f * static_cast<float>(s + 1) *
                                         static_cast<float>(f) / 48000.0f);
        }
        views.push_back(av::audio::ConstAudioBufferView{inputs[s].data(), 1, 512});
    }
    av::audio::TransportInfo transport;
    transport.playing = true;
    mixer->process(av::audio::AudioBufferView{out.data(), 2, 512}, views, transport);

    av::ui::Ui ui(460.0f, 340.0f);
    av::mixer::MixerView view(ui, *mixer, {"Drums", "Bass", "Keys", "Lead"});
    view.sync_meters();
    av::ui::Canvas canvas(460, 340);
    ui.render(canvas, av::ui::Theme{});
    const auto written = av::ui::write_png(path, canvas);
    if (!written.ok()) {
        std::fprintf(stderr, "%s\n", written.error().message.c_str());
        return 1;
    }
    std::printf("Wrote mixer snapshot to %s\n", path);
    return 0;
}

int run(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) {
            print_version();
            return 0;
        }
        if (std::strcmp(argv[i], "--list-devices") == 0) {
            return list_devices();
        }
        if (std::strcmp(argv[i], "--ui-snapshot") == 0 && i + 1 < argc) {
            return ui_snapshot(argv[i + 1]);
        }
        if (std::strcmp(argv[i], "--mixer-snapshot") == 0 && i + 1 < argc) {
            return mixer_snapshot(argv[i + 1]);
        }
    }

    av::core::Logger::info("AudioVision started. Use --version or --list-devices.");
    return 0;
}

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "AudioVision: fatal error: %s\n", error.what());
        return 1;
    } catch (...) {
        std::fprintf(stderr, "AudioVision: fatal error\n");
        return 1;
    }
}
