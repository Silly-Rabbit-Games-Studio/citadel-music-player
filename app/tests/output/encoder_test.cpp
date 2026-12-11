#include <array>
#include <cstddef>

#include <gtest/gtest.h>

#include "rabbitstudio/output/encoder.hpp"
#include "rabbitstudio/output/output_engine.hpp"
#include "rabbitstudio/output/live_media_packet.hpp"
#include "rabbitstudio/output/ffmpeg_aac_encoder.hpp"
#include "rabbitstudio/output/ffmpeg_h264_encoder.hpp"

namespace rabbitstudio {
namespace {

class CollectingOutputTarget final : public IOutputTarget {
public:
    Result<void> open(const OutputConfig&) override {
        open_ = true;
        return {};
    }
    Result<void> push(const EncodedPacket& packet) override {
        if (!open_) {
            return Error{ErrorCode::Internal, "Target is closed"};
        }
        last_timestamp_ = packet.timestamp_ns;
        return {};
    }
    Result<void> push_live(const LiveMediaPacket& packet) override {
        if (!open_) {
            return Error{ErrorCode::Internal, "Target is closed"};
        }
        last_live_kind_ = packet.kind;
        return {};
    }
    Result<void> finish() override {
        open_ = false;
        return {};
    }

    std::uint64_t last_timestamp() const noexcept { return last_timestamp_; }
    MediaKind last_live_kind() const noexcept { return last_live_kind_; }

private:
    bool open_{false};
    std::uint64_t last_timestamp_{0};
    MediaKind last_live_kind_{MediaKind::Video};
};

}  // namespace

TEST(OutputEngineTest, MatchingRecordAndStreamSettingsShareEncoder) {
    OutputEngine engine;
    const auto config = EncoderConfig::test_h264_1080p60();

    ASSERT_TRUE(engine.start_recording(config).has_value());
    ASSERT_TRUE(engine.start_stream(config).has_value());

    EXPECT_EQ(engine.encoder_instance_count(), 1u);
}

TEST(OutputEngineTest, DifferentSettingsUseASecondEncoder) {
    OutputEngine engine;
    const auto recording_config = EncoderConfig::test_h264_1080p60();
    auto stream_config = recording_config;
    stream_config.bitrate_kbps = 4500;

    ASSERT_TRUE(engine.start_recording(recording_config).has_value());
    ASSERT_TRUE(engine.start_stream(stream_config).has_value());

    EXPECT_EQ(engine.encoder_instance_count(), 2u);
}

TEST(OutputEngineTest, StreamKeyConfigurationRequiresServerAndKey) {
    OutputEngine engine;
    auto config = OutputConfig::test_rtmp();

    EXPECT_FALSE(engine.start_stream(config).has_value());

    config.stream_key = "test-key";
    config.endpoint.clear();
    EXPECT_FALSE(engine.start_stream(config).has_value());
}

TEST(EncoderTest, ReferenceEncoderProducesBoundedPacket) {
    ReferenceEncoderBackend encoder;
    const auto config = EncoderConfig::test_h264_1080p60();
    ASSERT_TRUE(encoder.open(config).has_value());
    const std::array<std::byte, 8> pixels{};
    const VideoFrame frame{1234, pixels};

    const auto packet = encoder.encode(frame);

    ASSERT_TRUE(packet.has_value());
    EXPECT_GT(packet.value().payload_size, 0u);
    EXPECT_LE(packet.value().payload_size, EncodedPacket::kMaxPayloadBytes);
    EXPECT_EQ(packet.value().timestamp_ns, 1234u);
}

TEST(OutputEngineTest, ConnectedStreamAcceptsPacketsUntilStopped) {
    CollectingOutputTarget target;
    OutputEngine engine(target);
    EncodedPacket packet;
    packet.codec = VideoCodec::H264;
    packet.timestamp_ns = 1000000;
    packet.keyframe = true;
    packet.payload_size = 4;

    EXPECT_FALSE(engine.push_stream_packet(packet).has_value());
    auto config = OutputConfig::test_rtmp();
    config.stream_key = "test-key";
    ASSERT_TRUE(engine.start_stream(config).has_value());
    EXPECT_TRUE(engine.push_stream_packet(packet).has_value());
    EXPECT_EQ(target.last_timestamp(), 1000000u);
    ASSERT_TRUE(engine.stop_stream().has_value());
    EXPECT_FALSE(engine.push_stream_packet(packet).has_value());
}

TEST(OutputEngineTest, ConnectedStreamRoutesLiveAudioPackets) {
    CollectingOutputTarget target;
    OutputEngine engine(target);
    auto config = OutputConfig::test_rtmp();
    config.stream_key = "test-key";
    ASSERT_TRUE(engine.start_stream(config).has_value());
    const LiveMediaPacket audio{MediaKind::Audio, MediaCodec::Aac, 100, false,
                                {std::byte{0x01}}};

    ASSERT_TRUE(engine.push_stream_packet(audio).has_value());
    EXPECT_EQ(target.last_live_kind(), MediaKind::Audio);
}

TEST(LivePacketValidatorTest, RejectsEmptyAndNonMonotonicPacketsPerTrack) {
    LivePacketValidator validator;
    LiveMediaPacket video{MediaKind::Video, MediaCodec::H264, 100, true, {std::byte{0x01}}};
    LiveMediaPacket audio{MediaKind::Audio, MediaCodec::Aac, 90, false, {std::byte{0x02}}};

    EXPECT_TRUE(validator.validate_and_advance(video).has_value());
    EXPECT_TRUE(validator.validate_and_advance(audio).has_value());

    video.timestamp_ns = 100;
    EXPECT_FALSE(validator.validate_and_advance(video).has_value());

    audio.payload.clear();
    audio.timestamp_ns = 200;
    EXPECT_FALSE(validator.validate_and_advance(audio).has_value());
}

TEST(RtmpOutputTest, AcceptsValidatedInterleavedVideoAndAudioPackets) {
    RtmpOutput output;
    ASSERT_TRUE(output.open(OutputConfig::test_rtmp()).has_value());

    const LiveMediaPacket video{MediaKind::Video, MediaCodec::H264, 100, true,
                                {std::byte{0x01}}};
    const LiveMediaPacket audio{MediaKind::Audio, MediaCodec::Aac, 90, false,
                                {std::byte{0x02}}};
    EXPECT_TRUE(output.push_live(video).has_value());
    EXPECT_TRUE(output.push_live(audio).has_value());

    auto invalid_audio = audio;
    invalid_audio.timestamp_ns = 80;
    EXPECT_FALSE(output.push_live(invalid_audio).has_value());
    EXPECT_TRUE(output.finish().has_value());
}

TEST(RtmpOutputTest, RealProviderStreamRequiresAacConfigurationBeforeConnecting) {
    RtmpOutput output;
    auto config = OutputConfig::test_rtmp();
    config.stream_key = "private-test-key";

    const auto result = output.open(config);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(EncoderTest, InstalledFfmpegCanEncodeLiveH264AndAac) {
    const auto support = detect_ffmpeg_live_encoder_support();

    ASSERT_TRUE(support.has_value());
    EXPECT_TRUE(support.value().h264);
    EXPECT_TRUE(support.value().aac);
}

TEST(EncoderTest, FfmpegAacEncoderProducesTimestampedAudioPackets) {
    FfmpegAacEncoder encoder;
    ASSERT_TRUE(encoder.open(48000, 2, 160000).has_value());
    std::vector<float> samples(4096u * 2u, 0.0F);

    auto encoded = encoder.encode(samples, 0);
    ASSERT_TRUE(encoded.has_value());
    auto flushed = encoder.flush();
    ASSERT_TRUE(flushed.has_value());
    auto packets = encoded.value();
    packets.insert(packets.end(), flushed.value().begin(), flushed.value().end());

    ASSERT_FALSE(packets.empty());
    LivePacketValidator validator;
    for (const auto& packet : packets) {
        EXPECT_EQ(packet.kind, MediaKind::Audio);
        EXPECT_EQ(packet.codec, MediaCodec::Aac);
        EXPECT_FALSE(packet.payload.empty());
        EXPECT_TRUE(validator.validate_and_advance(packet).has_value());
    }
}

TEST(EncoderTest, FfmpegAacEncoderExposesMuxerConfigurationAfterOpen) {
    FfmpegAacEncoder encoder;
    EXPECT_FALSE(encoder.codec_config().has_value());

    ASSERT_TRUE(encoder.open(48000, 2, 160000).has_value());
    const auto config = encoder.codec_config();

    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config.value().sample_rate, 48000u);
    EXPECT_EQ(config.value().channels, 2u);
    EXPECT_EQ(config.value().bitrate_bps, 160000u);
    EXPECT_FALSE(config.value().extradata.empty());
}

TEST(EncoderTest, FfmpegH264EncoderProducesProviderReadyPacketAndConfiguration) {
    FfmpegH264Encoder encoder;
    EncoderConfig config;
    config.codec = VideoCodec::H264;
    config.width = 64;
    config.height = 64;
    config.frames_per_second = 30;
    config.bitrate_kbps = 500;
    ASSERT_TRUE(encoder.open(config).has_value());
    const auto codec_config = encoder.codec_config();
    ASSERT_TRUE(codec_config.has_value());
    EXPECT_FALSE(codec_config.value().extradata.empty());

    std::vector<std::byte> bgra(64u * 64u * 4u, std::byte{0x20});
    auto packets = encoder.encode_bgra(bgra, 1000000);
    ASSERT_TRUE(packets.has_value());
    auto flushed = encoder.flush();
    ASSERT_TRUE(flushed.has_value());
    auto output = packets.value();
    output.insert(output.end(), flushed.value().begin(), flushed.value().end());

    ASSERT_FALSE(output.empty());
    EXPECT_EQ(output.front().kind, MediaKind::Video);
    EXPECT_EQ(output.front().codec, MediaCodec::H264);
    EXPECT_TRUE(output.front().keyframe);
    EXPECT_FALSE(output.front().payload.empty());
}

}  // namespace rabbitstudio
