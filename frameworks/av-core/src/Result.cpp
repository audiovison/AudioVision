#include "av/core/Result.hpp"

namespace av::core {

std::string_view to_string(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::InvalidArgument:
        return "InvalidArgument";
    case ErrorCode::OutOfRange:
        return "OutOfRange";
    case ErrorCode::NotFound:
        return "NotFound";
    case ErrorCode::ParseError:
        return "ParseError";
    case ErrorCode::IoError:
        return "IoError";
    case ErrorCode::Unsupported:
        return "Unsupported";
    case ErrorCode::InvalidState:
        return "InvalidState";
    case ErrorCode::ResourceExhausted:
        return "ResourceExhausted";
    }
    return "Unknown";
}

} // namespace av::core
