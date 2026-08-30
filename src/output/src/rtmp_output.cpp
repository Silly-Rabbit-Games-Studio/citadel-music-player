#include "rabbitstudio/output/output_target.hpp"

#include <algorithm>

namespace rabbitstudio {

Result<void> RtmpOutput::open(const OutputConfig& config) {
    if (config.kind != OutputKind::RtmpStream || config.endpoint.empty()) {
        return Error{ErrorCode::InvalidArgument, "RTMP output requires a non-empty endpoint"};
    }
    reconnect_attempt_ = 0;
    state_ = RtmpState::Connected;
    return {};
}

Result<void> RtmpOutput::push(const EncodedPacket&) {
    if (state_ != RtmpState::Connected) {
        return Error{ErrorCode::Io, "RTMP output is not connected"};
    }
    return {};
}

Result<void> RtmpOutput::finish() {
    if (state_ == RtmpState::Closed || state_ == RtmpState::Finished) {
        return Error{ErrorCode::Internal, "RTMP output is not open"};
    }
    state_ = RtmpState::Finished;
    return {};
}

void RtmpOutput::notify_transport_failure() noexcept {
    state_ = RtmpState::Reconnecting;
    reconnect_attempt_ = std::min<std::uint32_t>(reconnect_attempt_ + 1, 32);
}

std::chrono::seconds RtmpOutput::reconnect_delay() const noexcept {
    if (reconnect_attempt_ == 0) {
        return std::chrono::seconds{0};
    }
    const auto exponent = std::min<std::uint32_t>(reconnect_attempt_ - 1, 5);
    const auto delay = std::uint32_t{1} << exponent;
    return std::chrono::seconds{std::min<std::uint32_t>(delay, 30)};
}

}  // namespace rabbitstudio
