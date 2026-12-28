#include "MiniTest.hpp"
#include "av/core/Result.hpp"

#include <stdexcept>
#include <string>

using av::core::Error;
using av::core::ErrorCode;
using av::core::Result;
using av::core::Status;

AV_TEST("Result holds a value on success") {
    Result<int> r = 42;
    AV_CHECK(r.ok());
    AV_CHECK(static_cast<bool>(r));
    AV_CHECK_EQ(r.value(), 42);
}

AV_TEST("Result holds an error on failure") {
    Result<int> r = Error{ErrorCode::NotFound, "missing"};
    AV_CHECK(!r.ok());
    AV_CHECK(r.error().code == ErrorCode::NotFound);
    AV_CHECK_EQ(r.error().message, std::string("missing"));
}

AV_TEST("value_or returns the fallback only for error results") {
    Result<int> good = 7;
    Result<int> bad = Error{ErrorCode::IoError, "x"};
    AV_CHECK_EQ(good.value_or(-1), 7);
    AV_CHECK_EQ(bad.value_or(-1), -1);
}

AV_TEST("Reading the value of an error result throws std::logic_error") {
    Result<int> bad = Error{ErrorCode::IoError, "x"};
    bool threw = false;
    try {
        (void)bad.value();
    } catch (const std::logic_error &) {
        threw = true;
    }
    AV_CHECK(threw);
}

AV_TEST("Reading the error of a success result throws std::logic_error") {
    Result<int> good = 1;
    bool threw = false;
    try {
        (void)good.error();
    } catch (const std::logic_error &) {
        threw = true;
    }
    AV_CHECK(threw);
}

AV_TEST("Status reports success and failure") {
    Status ok_status = std::monostate{};
    Status failed = Error{ErrorCode::Unsupported, "no"};
    AV_CHECK(ok_status.ok());
    AV_CHECK(!failed.ok());
}

AV_TEST("ErrorCode names are stable") {
    AV_CHECK_EQ(av::core::to_string(ErrorCode::ParseError), std::string_view("ParseError"));
    AV_CHECK_EQ(av::core::to_string(ErrorCode::ResourceExhausted),
                std::string_view("ResourceExhausted"));
}
