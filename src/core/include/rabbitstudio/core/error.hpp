#pragma once

#include <string>

namespace rabbitstudio {

enum class ErrorCode {
    InvalidArgument,
    NotFound,
    PermissionDenied,
    Unsupported,
    Io,
    Internal,
};

struct Error {
    ErrorCode code;
    std::string message;
};

}  // namespace rabbitstudio
