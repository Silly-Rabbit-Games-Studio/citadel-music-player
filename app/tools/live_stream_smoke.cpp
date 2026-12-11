#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numbers>
#include <thread>
#include <vector>

#include "rabbitstudio/output/ffmpeg_aac_encoder.hpp"
#include "rabbitstudio/output/ffmpeg_h264_encoder.hpp"
#include "rabbitstudio/output/output_target.hpp"

namespace {

bool send_packets(rabbitstudio::RtmpOutput& output,
                  const std::vector<rabbitstudio::LiveMediaPacket>& packets,
                  std::uint64_t& count) {
    for (const auto& packet : packets) {
        const auto result = output.push_live(packet);
        if (!result.has_value()) {
            std::cerr << result.error().message << '\n';
            return false;
        }
        ++count;
    }
    return true;
}

}  // namespace

int main() {
    using namespace rabbitstudio;
    EncoderConfig video_config;
    video_config.codec = VideoCodec::H264;
    video_config.width = 640;
    video_config.height = 360;
    video_config.frames_per_second = 30;
    video_config.bitrate_kbps = 1500;

    FfmpegH264Encoder video;
    FfmpegAacEncoder audio;
    auto result = video.open(video_config);
    if (!result.has_value()) { std::cerr << result.error().message << '\n'; return 1; }
    result = audio.open(48000, 2, 160000);
    if (!result.has_value()) { std::cerr << result.error().message << '\n'; return 1; }

    OutputConfig output_config;
    output_config.kind = OutputKind::RtmpStream;
    output_config.encoder = video_config;
    output_config.endpoint = "rtmp://127.0.0.1:1935/live";
    output_config.stream_key = "rabbit-smoke";
    const auto video_setup = video.codec_config();
    const auto audio_setup = audio.codec_config();
    if (!video_setup.has_value() || !audio_setup.has_value()) return 1;
    output_config.video = video_setup.value();
    output_config.audio = audio_setup.value();

    RtmpOutput output;
    result = output.open(output_config);
    if (!result.has_value()) { std::cerr << result.error().message << '\n'; return 1; }

    std::vector<std::byte> bgra(640u * 360u * 4u);
    std::vector<float> samples(1600u * 2u);
    std::uint64_t video_packets = 0;
    std::uint64_t audio_packets = 0;
    constexpr std::uint64_t base_timestamp = 1;
    for (std::uint32_t frame = 0; frame < 90; ++frame) {
        for (std::uint32_t y = 0; y < 360; ++y) {
            for (std::uint32_t x = 0; x < 640; ++x) {
                const auto index = (static_cast<std::size_t>(y) * 640u + x) * 4u;
                bgra[index] = std::byte{static_cast<unsigned char>((x + frame * 4u) % 256u)};
                bgra[index + 1] = std::byte{static_cast<unsigned char>((y + frame * 2u) % 256u)};
                bgra[index + 2] = std::byte{static_cast<unsigned char>((x + y + frame) % 256u)};
                bgra[index + 3] = std::byte{0xff};
            }
        }
        const auto timestamp = base_timestamp + static_cast<std::uint64_t>(frame) * 1000000000ull / 30u;
        auto encoded_video = video.encode_bgra(bgra, timestamp);
        if (!encoded_video.has_value() || !send_packets(output, encoded_video.value(), video_packets)) return 1;

        for (std::size_t sample = 0; sample < 1600u; ++sample) {
            const auto absolute_sample = static_cast<std::uint64_t>(frame) * 1600u + sample;
            const auto value = 0.15F * static_cast<float>(std::sin(
                2.0 * std::numbers::pi * 440.0 * static_cast<double>(absolute_sample) / 48000.0));
            samples[sample * 2u] = value;
            samples[sample * 2u + 1u] = value;
        }
        auto encoded_audio = audio.encode(samples, timestamp);
        if (!encoded_audio.has_value() || !send_packets(output, encoded_audio.value(), audio_packets)) return 1;
        std::this_thread::sleep_for(std::chrono::milliseconds{33});
    }
    const auto video_flush = video.flush();
    const auto audio_flush = audio.flush();
    if (!video_flush.has_value() || !audio_flush.has_value() ||
        !send_packets(output, video_flush.value(), video_packets) ||
        !send_packets(output, audio_flush.value(), audio_packets)) return 1;
    result = output.finish();
    if (!result.has_value()) { std::cerr << result.error().message << '\n'; return 1; }
    std::cout << "RTMP smoke completed: " << video_packets << " video packets, "
              << audio_packets << " audio packets\n";
    return video_packets > 0 && audio_packets > 0 ? 0 : 1;
}
