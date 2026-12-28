// AudioVision application entry point.
//
// M00 scope: the application only proves that the foundation builds and links.
// It does not open audio devices or windows yet (see M02 and M06).

#include "av/core/Log.hpp"
#include "av/core/Version.hpp"

#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    const auto version = av::core::version();

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) {
            std::printf("%.*s %d.%d.%d\n", static_cast<int>(av::core::product_name().size()),
                        av::core::product_name().data(), version.major, version.minor,
                        version.patch);
            return 0;
        }
    }

    av::core::Logger::info("AudioVision foundation build started");
    av::core::Logger::info("No audio device or UI is initialised in M00.");
    return 0;
}
