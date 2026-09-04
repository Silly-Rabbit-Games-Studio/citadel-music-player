#pragma once

#include <cstddef>

#include "rabbitstudio/output/encoder.hpp"
#include "rabbitstudio/output/output_target.hpp"

namespace rabbitstudio {

class OutputEngine {
public:
    OutputEngine() = default;
    explicit OutputEngine(IOutputTarget& stream_target) noexcept : stream_target_(&stream_target) {}
    Result<void> start_recording(const EncoderConfig& config);
    Result<void> start_stream(const EncoderConfig& config);
    Result<void> start_stream(const OutputConfig& config);
    Result<void> push_stream_packet(const EncodedPacket& packet);
    Result<void> push_stream_packet(const LiveMediaPacket& packet);
    Result<void> stop_recording();
    Result<void> stop_stream();
    std::size_t encoder_instance_count() const noexcept;

private:
    struct OutputSlot {
        bool active{false};
        EncoderConfig config{};
    };

    Result<void> start_slot(std::size_t index, const EncoderConfig& config);

    OutputSlot recording_{};
    OutputSlot stream_{};
    RtmpOutput stream_output_{};
    IOutputTarget* stream_target_{&stream_output_};
};

}  // namespace rabbitstudio
