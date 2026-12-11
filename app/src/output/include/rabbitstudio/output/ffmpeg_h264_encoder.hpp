#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "rabbitstudio/output/encoder.hpp"
#include "rabbitstudio/output/live_media_packet.hpp"

namespace rabbitstudio {

struct H264CodecConfig {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::uint32_t frames_per_second{0};
    std::uint32_t bitrate_kbps{0};
    std::vector<std::byte> extradata;
};

class FfmpegH264Encoder final {
public:
    FfmpegH264Encoder();
    ~FfmpegH264Encoder();
    FfmpegH264Encoder(const FfmpegH264Encoder&) = delete;
    FfmpegH264Encoder& operator=(const FfmpegH264Encoder&) = delete;

    Result<void> open(const EncoderConfig& config);
    Result<H264CodecConfig> codec_config() const;
    Result<std::vector<LiveMediaPacket>> encode_bgra(std::span<const std::byte> bgra,
                                                     std::uint64_t timestamp_ns);
    Result<std::vector<LiveMediaPacket>> flush();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
