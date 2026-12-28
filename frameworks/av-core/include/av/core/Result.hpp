#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace av::core {

enum class ErrorCode : std::uint16_t {
    InvalidArgument = 1,
    OutOfRange,
    NotFound,
    ParseError,
    IoError,
    Unsupported,
    InvalidState,
    ResourceExhausted,
};

[[nodiscard]] std::string_view to_string(ErrorCode code) noexcept;

struct Error {
    ErrorCode code{ErrorCode::InvalidArgument};
    std::string message;
};

// Result<T> holds either a value or an Error. It is used for recoverable
// failures on setup and control paths. It must not be used to report errors
// from the audio callback.
template <class T> class [[nodiscard]] Result {
public:
    Result(T value)
        : storage_(std::in_place_index<0>, std::move(value)) {} // NOLINT implicit by design
    Result(Error error)
        : storage_(std::in_place_index<1>, std::move(error)) {} // NOLINT implicit by design

    [[nodiscard]] bool ok() const noexcept { return storage_.index() == 0; }
    explicit operator bool() const noexcept { return ok(); }

    // Accessing the value of an error result is a programming error and throws std::logic_error.
    [[nodiscard]] T &value() & {
        ensure_ok();
        return std::get<0>(storage_);
    }
    [[nodiscard]] const T &value() const & {
        ensure_ok();
        return std::get<0>(storage_);
    }
    [[nodiscard]] T &&value() && {
        ensure_ok();
        return std::get<0>(std::move(storage_));
    }

    [[nodiscard]] const Error &error() const {
        if (ok()) {
            throw std::logic_error("Result::error() called on a successful result");
        }
        return std::get<1>(storage_);
    }

    [[nodiscard]] T value_or(T fallback) const {
        return ok() ? std::get<0>(storage_) : std::move(fallback);
    }

private:
    void ensure_ok() const {
        if (!ok()) {
            throw std::logic_error("Result::value() called on an error result");
        }
    }

    std::variant<T, Error> storage_;
};

// Status is a Result without a payload, for operations that only succeed or fail.
using Status = Result<std::monostate>;

} // namespace av::core
