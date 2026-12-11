#include "rabbitstudio/output/macos_encoder.hpp"

namespace rabbitstudio {

std::vector<EncoderDescriptor> MacVideoToolboxEncoder::enumerate() const {
    return {};
}

Result<void> MacVideoToolboxEncoder::open(const EncoderConfig&) {
    return Error{ErrorCode::Unsupported, "VideoToolbox adapter is not connected in this Windows build"};
}

Result<EncodedPacket> MacVideoToolboxEncoder::encode(const VideoFrame&) {
    return Error{ErrorCode::Internal, "VideoToolbox encoder is not open"};
}

Result<void> MacVideoToolboxEncoder::flush(PacketSink&) {
    return Error{ErrorCode::Internal, "VideoToolbox encoder is not open"};
}

Result<void> MacVideoToolboxEncoder::close() {
    return {};
}

}  // namespace rabbitstudio
