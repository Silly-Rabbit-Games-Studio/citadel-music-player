#include "rabbitstudio/capture/linux_adapters.hpp"

namespace rabbitstudio {

Result<void> LinuxX11Capture::start(const CaptureConfig&) {
    status_ = {SourceStatusKind::DriverUnsupported,
                "X11 capture adapter requires the optional XComposite/XShm runtime"};
    return Error{ErrorCode::Unsupported, status_.message};
}

Result<void> LinuxX11Capture::stop() {
    status_ = {SourceStatusKind::Stopped, "X11 capture stopped"};
    return {};
}

std::optional<CapturedFrame> LinuxX11Capture::acquire_frame() {
    (void)pool_;
    return std::nullopt;
}

}  // namespace rabbitstudio
