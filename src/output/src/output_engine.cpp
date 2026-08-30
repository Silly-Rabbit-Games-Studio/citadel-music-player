#include "rabbitstudio/output/output_engine.hpp"

namespace rabbitstudio {

Result<void> OutputEngine::start_slot(std::size_t index, const EncoderConfig& config) {
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0 || config.bitrate_kbps == 0) {
        return Error{ErrorCode::InvalidArgument, "Encoder dimensions, frame rate, and bitrate must be positive"};
    }

    auto& slot = index == 0 ? recording_ : stream_;
    slot.active = true;
    slot.config = config;
    return {};
}

Result<void> OutputEngine::start_recording(const EncoderConfig& config) {
    return start_slot(0, config);
}

Result<void> OutputEngine::start_stream(const EncoderConfig& config) {
    return start_slot(1, config);
}

Result<void> OutputEngine::stop_recording() {
    recording_.active = false;
    return {};
}

Result<void> OutputEngine::stop_stream() {
    stream_.active = false;
    return {};
}

std::size_t OutputEngine::encoder_instance_count() const noexcept {
    if (!recording_.active && !stream_.active) {
        return 0;
    }
    if (recording_.active && stream_.active && recording_.config == stream_.config) {
        return 1;
    }
    return static_cast<std::size_t>(recording_.active) + static_cast<std::size_t>(stream_.active);
}

std::vector<EncoderDescriptor> ReferenceEncoderBackend::enumerate() const {
    return {EncoderDescriptor{"Rabbit Reference Encoder", VideoCodec::H264, false}};
}

Result<void> ReferenceEncoderBackend::open(const EncoderConfig& config) {
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0) {
        return Error{ErrorCode::InvalidArgument, "Encoder dimensions and frame rate must be positive"};
    }
    config_ = config;
    open_ = true;
    return {};
}

Result<EncodedPacket> ReferenceEncoderBackend::encode(const VideoFrame& frame) {
    if (!open_) {
        return Error{ErrorCode::Internal, "Encoder is not open"};
    }

    EncodedPacket packet;
    packet.timestamp_ns = frame.timestamp_ns;
    packet.codec = config_.codec;
    packet.keyframe = true;
    packet.payload_size = 8;
    for (std::size_t index = 0; index < packet.payload_size; ++index) {
        packet.payload[index] = std::byte{static_cast<unsigned char>((frame.timestamp_ns >> (index * 8)) & 0xffu)};
    }
    return packet;
}

Result<void> ReferenceEncoderBackend::flush(PacketSink& sink) {
    if (!open_) {
        return Error{ErrorCode::Internal, "Encoder is not open"};
    }
    EncodedPacket end;
    end.codec = config_.codec;
    end.end_of_stream = true;
    return sink.push(end);
}

Result<void> ReferenceEncoderBackend::close() {
    open_ = false;
    return {};
}

}  // namespace rabbitstudio
