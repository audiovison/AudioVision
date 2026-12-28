#include "MiniTest.hpp"
#include "av/core/Version.hpp"

AV_TEST("Version reports the CMake-provided project version") {
    const auto v = av::core::version();
    AV_CHECK_EQ(v.major, AV_VERSION_MAJOR);
    AV_CHECK_EQ(v.minor, AV_VERSION_MINOR);
    AV_CHECK_EQ(v.patch, AV_VERSION_PATCH);
}

AV_TEST("Product name is AudioVision") {
    AV_CHECK_EQ(av::core::product_name(), std::string_view("AudioVision"));
}
