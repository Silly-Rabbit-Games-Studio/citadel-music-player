#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

enum class VideoCodec { H264, Hevc, Av1 };

struct EncoderConfig {
    VideoCodec codec{VideoCodec::H264};
    std::uint32_t width{1920};
    std::uint32_t height{1080};
    std::uint32_t frames_per_second{60};
    std::uint32_t bitrate_kbps{6000};
    bool hardware_preferred{true};

    static EncoderConfig test_h264_1080p60() {
        return EncoderConfig{VideoCodec::H264, 1920, 1080, 60, 6000, true};
    }

    friend constexpr bool operator==(EncoderConfig, EncoderConfig) noexcept = default;
};

struct EncoderDescriptor {
    std::string name;
    VideoCodec codec{VideoCodec::H264};
    bool hardware{false};
};

struct LiveEncoderSupport {
    bool h264{false};
    bool aac{false};
};

struct VideoFrame {
    std::uint64_t timestamp_ns{0};
    std::span<const std::byte> pixels;
};

struct EncodedPacket {
    static constexpr std::size_t kMaxPayloadBytes = 4096;

    std::uint64_t timestamp_ns{0};
    VideoCodec codec{VideoCodec::H264};
    bool keyframe{false};
    bool end_of_stream{false};
    std::size_t payload_size{0};
    std::array<std::byte, kMaxPayloadBytes> payload{};
};

class PacketSink {
public:
    virtual ~PacketSink() = default;
    virtual Result<void> push(const EncodedPacket& packet) = 0;
};

class IEncoderBackend {
public:
    virtual ~IEncoderBackend() = default;
    virtual std::vector<EncoderDescriptor> enumerate() const = 0;
    virtual Result<void> open(const EncoderConfig& config) = 0;
    virtual Result<EncodedPacket> encode(const VideoFrame& frame) = 0;
    virtual Result<void> flush(PacketSink& sink) = 0;
    virtual Result<void> close() = 0;
};

// Deterministic backend used to exercise the bounded output pipeline before
// native Media Foundation and FFmpeg encoders are attached.
class ReferenceEncoderBackend final : public IEncoderBackend {
public:
    std::vector<EncoderDescriptor> enumerate() const override;
    Result<void> open(const EncoderConfig& config) override;
    Result<EncodedPacket> encode(const VideoFrame& frame) override;
    Result<void> flush(PacketSink& sink) override;
    Result<void> close() override;

private:
    EncoderConfig config_{};
    bool open_{false};
};

Result<void> validate_media_foundation_encoder_config(const EncoderConfig& config);
Result<LiveEncoderSupport> detect_ffmpeg_live_encoder_support();

}  // namespace rabbitstudio
