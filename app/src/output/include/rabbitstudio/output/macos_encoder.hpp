#pragma once

#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

class MacVideoToolboxEncoder final : public IEncoderBackend {
public:
    std::vector<EncoderDescriptor> enumerate() const override;
    Result<void> open(const EncoderConfig& config) override;
    Result<EncodedPacket> encode(const VideoFrame& frame) override;
    Result<void> flush(PacketSink& sink) override;
    Result<void> close() override;
};

}  // namespace rabbitstudio
