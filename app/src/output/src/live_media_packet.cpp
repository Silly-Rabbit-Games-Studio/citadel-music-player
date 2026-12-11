#include "rabbitstudio/output/live_media_packet.hpp"

namespace rabbitstudio {

Result<void> LivePacketValidator::validate_and_advance(const LiveMediaPacket& packet) {
    if (packet.payload.empty() || packet.payload.size() > kMaxPayloadBytes) {
        return Error{ErrorCode::InvalidArgument, "Live media packets must have a bounded non-empty payload"};
    }
    if ((packet.kind == MediaKind::Video && packet.codec != MediaCodec::H264) ||
        (packet.kind == MediaKind::Audio && packet.codec != MediaCodec::Aac)) {
        return Error{ErrorCode::InvalidArgument, "Live media packet codec does not match its track"};
    }

    auto& last = packet.kind == MediaKind::Video ? last_video_timestamp_ : last_audio_timestamp_;
    auto& has_timestamp = packet.kind == MediaKind::Video ? has_video_ : has_audio_;
    if (has_timestamp && packet.timestamp_ns <= last) {
        return Error{ErrorCode::InvalidArgument, "Live media timestamps must increase within each track"};
    }
    last = packet.timestamp_ns;
    has_timestamp = true;
    return {};
}

}  // namespace rabbitstudio
