#include "MiniTest.hpp"
#include "av/audio/DeviceManager.hpp"
#include "av/audio/NullBackend.hpp"

#include <memory>
#include <string>
#include <utility>

using av::audio::AudioBackend;
using av::audio::AudioDevice;
using av::audio::DeviceInfo;
using av::audio::DeviceManager;
using av::audio::Direction;
using av::audio::StreamConfig;
using av::core::ErrorCode;

namespace {

// A backend whose enumeration always fails, to check that the manager keeps going.
class BrokenBackend final : public AudioBackend {
public:
    std::string_view name() const noexcept override { return "Broken"; }
    av::core::Result<std::vector<DeviceInfo>> enumerate() override {
        return av::core::Error{ErrorCode::IoError, "simulated failure"};
    }
    av::core::Result<std::unique_ptr<AudioDevice>> open(std::string_view, Direction,
                                                        const StreamConfig&) override {
        return av::core::Error{ErrorCode::IoError, "simulated failure"};
    }
};

} // namespace

AV_TEST("DeviceManager lists devices from every registered backend") {
    DeviceManager manager;
    manager.add_backend(std::make_unique<av::audio::NullBackend>());
    const auto devices = manager.enumerate();
    AV_CHECK_EQ(devices.size(), std::size_t{1});
    if (devices.size() == 1) {
        AV_CHECK_EQ(devices[0].backend, std::string("Null"));
        AV_CHECK(devices[0].is_default);
    }
}

AV_TEST("A failing backend is skipped and does not hide the others") {
    DeviceManager manager;
    manager.add_backend(std::make_unique<BrokenBackend>());
    manager.add_backend(std::make_unique<av::audio::NullBackend>());
    AV_CHECK_EQ(manager.backend_count(), std::size_t{2});
    AV_CHECK_EQ(manager.enumerate().size(), std::size_t{1});
}

AV_TEST("open_default opens the default device for the direction") {
    DeviceManager manager;
    manager.add_backend(std::make_unique<av::audio::NullBackend>());
    StreamConfig requested;
    requested.sample_rate = 44100;
    requested.buffer_frames = 128;

    auto device = manager.open_default(Direction::Output, requested);
    AV_CHECK(device.ok());
    if (device.ok()) {
        AV_CHECK(device.value()->is_open());
        AV_CHECK_EQ(device.value()->config().sample_rate, std::uint32_t{44100});
        AV_CHECK_EQ(device.value()->config().buffer_frames, std::uint32_t{128});
    }
}

AV_TEST("open validates the configuration before calling a backend") {
    DeviceManager manager;
    manager.add_backend(std::make_unique<av::audio::NullBackend>());
    StreamConfig bad;
    bad.channels = 0;
    auto device = manager.open("Null", "null", Direction::Output, bad);
    AV_CHECK(!device.ok());
    AV_CHECK(device.error().code == ErrorCode::OutOfRange);
}

AV_TEST("open reports NotFound for an unknown backend or device") {
    DeviceManager manager;
    manager.add_backend(std::make_unique<av::audio::NullBackend>());
    AV_CHECK(manager.open("ASIO", "null", Direction::Output, StreamConfig{}).error().code ==
             ErrorCode::NotFound);
    AV_CHECK(manager.open("Null", "missing", Direction::Output, StreamConfig{}).error().code ==
             ErrorCode::NotFound);
}

AV_TEST("open_default reports NotFound when no backend is registered") {
    DeviceManager manager;
    AV_CHECK(manager.open_default(Direction::Output, StreamConfig{}).error().code ==
             ErrorCode::NotFound);
}

AV_TEST("create_platform_backends always includes the Null backend last") {
    auto backends = av::audio::create_platform_backends();
    AV_CHECK(!backends.empty());
    if (!backends.empty()) {
        AV_CHECK_EQ(backends.back()->name(), std::string_view("Null"));
    }
}
