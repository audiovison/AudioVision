// AudioVision application entry point.
//
// Current scope (M02): version information and audio device discovery.
// Playback, the UI and project handling come in later milestones.

#include "av/audio/DeviceManager.hpp"
#include "av/core/Log.hpp"
#include "av/core/Version.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>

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

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) {
            print_version();
            return 0;
        }
        if (std::strcmp(argv[i], "--list-devices") == 0) {
            return list_devices();
        }
    }

    av::core::Logger::info("AudioVision started. Use --version or --list-devices.");
    return 0;
}
