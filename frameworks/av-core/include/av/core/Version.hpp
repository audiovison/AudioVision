#pragma once

#include <string_view>

namespace av::core {

// Version constants are generated from the top-level project() call by CMake
// through the AV_VERSION_* definitions. Fallbacks keep the header usable in
// isolation (e.g. IDE indexers).
#ifndef AV_VERSION_MAJOR
#define AV_VERSION_MAJOR 0
#endif
#ifndef AV_VERSION_MINOR
#define AV_VERSION_MINOR 0
#endif
#ifndef AV_VERSION_PATCH
#define AV_VERSION_PATCH 1
#endif

struct Version {
    int major;
    int minor;
    int patch;
};

[[nodiscard]] constexpr Version version() noexcept {
    return Version{AV_VERSION_MAJOR, AV_VERSION_MINOR, AV_VERSION_PATCH};
}

[[nodiscard]] constexpr std::string_view product_name() noexcept {
    return "AudioVision";
}

} // namespace av::core
