#include "rabbitstudio/output/linux_encoder.hpp"

namespace rabbitstudio {

std::vector<EncoderDescriptor> LinuxVaapiEncoder::enumerate() const {
    return {};
}

Result<void> LinuxVaapiEncoder::open(const EncoderConfig&) {
    return Error{ErrorCode::Unsupported, "VA-API adapter is not connected in this Windows build"};
}

Result<EncodedPacket> LinuxVaapiEncoder::encode(const VideoFrame&) {
    return Error{ErrorCode::Internal, "VA-API encoder is not open"};
}

Result<void> LinuxVaapiEncoder::flush(PacketSink&) {
    return Error{ErrorCode::Internal, "VA-API encoder is not open"};
}

Result<void> LinuxVaapiEncoder::close() {
    return {};
}

}  // namespace rabbitstudio
