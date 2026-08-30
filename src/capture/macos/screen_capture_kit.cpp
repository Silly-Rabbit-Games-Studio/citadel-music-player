#include "rabbitstudio/capture/macos_adapters.hpp"

namespace rabbitstudio {

Result<void> MacScreenCapture::start(const CaptureConfig& config) {
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0) {
        status_ = {SourceStatusKind::Stopped, "ScreenCaptureKit dimensions and frame rate must be positive"};
        return Error{ErrorCode::InvalidArgument, status_.message};
    }
    status_ = {SourceStatusKind::PermissionRequired,
               "macOS screen recording permission is required before ScreenCaptureKit can start"};
    return Error{ErrorCode::PermissionDenied, status_.message};
}

Result<void> MacScreenCapture::stop() {
    status_ = {SourceStatusKind::Stopped, "Screen capture stopped"};
    return {};
}

std::optional<CapturedFrame> MacScreenCapture::acquire_frame() {
    (void)pool_;
    return std::nullopt;
}

}  // namespace rabbitstudio
