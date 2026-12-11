#include "rabbitstudio/capture/linux_adapters.hpp"

namespace rabbitstudio {

Result<void> LinuxPipeWirePortalCapture::start(const CaptureConfig& config) {
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0) {
        status_ = {SourceStatusKind::Stopped, "PipeWire capture dimensions and frame rate must be positive"};
        return Error{ErrorCode::InvalidArgument, status_.message};
    }
    status_ = {SourceStatusKind::PermissionRequired,
               "Wayland screen capture requires an approved PipeWire portal session"};
    return Error{ErrorCode::PermissionDenied, status_.message};
}

Result<void> LinuxPipeWirePortalCapture::stop() {
    status_ = {SourceStatusKind::Stopped, "PipeWire portal capture stopped"};
    return {};
}

std::optional<CapturedFrame> LinuxPipeWirePortalCapture::acquire_frame() {
    (void)pool_;
    return std::nullopt;
}

}  // namespace rabbitstudio
