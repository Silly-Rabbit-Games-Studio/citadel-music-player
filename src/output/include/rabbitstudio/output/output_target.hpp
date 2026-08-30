#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>

#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

enum class OutputKind { Recording, RtmpStream };

struct OutputConfig {
    OutputKind kind{OutputKind::Recording};
    EncoderConfig encoder{};
    std::filesystem::path path;
    std::string endpoint;

    static OutputConfig test_rtmp() {
        return OutputConfig{OutputKind::RtmpStream, EncoderConfig::test_h264_1080p60(), {},
                             "rtmp://127.0.0.1/live/test"};
    }
};

class IOutputTarget : public PacketSink {
public:
    ~IOutputTarget() override = default;
    virtual Result<void> open(const OutputConfig& config) = 0;
    virtual Result<void> finish() = 0;
};

enum class RtmpState { Closed, Connecting, Connected, Reconnecting, Finished };

class RtmpOutput final : public IOutputTarget {
public:
    Result<void> open(const OutputConfig& config) override;
    Result<void> push(const EncodedPacket& packet) override;
    Result<void> finish() override;

    void notify_transport_failure() noexcept;
    RtmpState state() const noexcept { return state_; }
    std::chrono::seconds reconnect_delay() const noexcept;

private:
    RtmpState state_{RtmpState::Closed};
    std::uint32_t reconnect_attempt_{0};
};

}  // namespace rabbitstudio
