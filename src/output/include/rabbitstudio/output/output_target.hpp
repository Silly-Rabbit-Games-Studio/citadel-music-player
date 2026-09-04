#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "rabbitstudio/output/encoder.hpp"
#include "rabbitstudio/output/ffmpeg_aac_encoder.hpp"
#include "rabbitstudio/output/ffmpeg_h264_encoder.hpp"
#include "rabbitstudio/output/live_media_packet.hpp"
#include "rabbitstudio/capture/capture_source.hpp"

namespace rabbitstudio {

enum class OutputKind { Recording, RtmpStream };

struct OutputConfig {
    OutputKind kind{OutputKind::Recording};
    EncoderConfig encoder{};
    std::filesystem::path path;
    std::string endpoint;
    std::string stream_key;
    std::string desktop_audio_device_id;
    std::string microphone_device_id;
    CaptureTarget capture_target{};
    float desktop_audio_gain{1.0F};
    float microphone_gain{1.0F};
    bool desktop_audio_muted{false};
    bool microphone_muted{false};
    std::optional<AacCodecConfig> audio;
    std::optional<H264CodecConfig> video;

    static OutputConfig test_rtmp() {
        OutputConfig config;
        config.kind = OutputKind::RtmpStream;
        config.encoder = EncoderConfig::test_h264_1080p60();
        config.endpoint = "rtmp://127.0.0.1/live/test";
        return config;
    }
};

class IOutputTarget : public PacketSink {
public:
    ~IOutputTarget() override = default;
    virtual Result<void> open(const OutputConfig& config) = 0;
    virtual Result<void> push_live(const LiveMediaPacket& packet) = 0;
    virtual Result<void> finish() = 0;
};

enum class RtmpState { Closed, Connecting, Connected, Reconnecting, Finished };

class RtmpOutput final : public IOutputTarget {
public:
    RtmpOutput();
    ~RtmpOutput() override;
    RtmpOutput(const RtmpOutput&) = delete;
    RtmpOutput& operator=(const RtmpOutput&) = delete;

    Result<void> open(const OutputConfig& config) override;
    Result<void> push(const EncodedPacket& packet) override;
    Result<void> push_live(const LiveMediaPacket& packet) override;
    Result<void> finish() override;

    void notify_transport_failure() noexcept;
    RtmpState state() const noexcept { return state_; }
    std::chrono::seconds reconnect_delay() const noexcept;

private:
    struct Impl;

    RtmpState state_{RtmpState::Closed};
    std::uint32_t reconnect_attempt_{0};
    LivePacketValidator live_packet_validator_;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
