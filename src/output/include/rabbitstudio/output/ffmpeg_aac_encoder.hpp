#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "rabbitstudio/output/live_media_packet.hpp"

namespace rabbitstudio {

struct AacCodecConfig {
    std::uint32_t sample_rate{0};
    std::uint16_t channels{0};
    std::uint32_t bitrate_bps{0};
    std::vector<std::byte> extradata;
};

class FfmpegAacEncoder final {
public:
    FfmpegAacEncoder();
    ~FfmpegAacEncoder();
    FfmpegAacEncoder(const FfmpegAacEncoder&) = delete;
    FfmpegAacEncoder& operator=(const FfmpegAacEncoder&) = delete;

    Result<void> open(std::uint32_t sample_rate, std::uint16_t channels, std::uint32_t bitrate_bps);
    Result<AacCodecConfig> codec_config() const;
    Result<std::vector<LiveMediaPacket>> encode(std::span<const float> interleaved_samples,
                                                std::uint64_t timestamp_ns);
    Result<std::vector<LiveMediaPacket>> flush();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
