#include <array>
#include <cstddef>

#include <gtest/gtest.h>

#include "rabbitstudio/output/encoder.hpp"
#include "rabbitstudio/output/output_engine.hpp"

namespace rabbitstudio {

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

}  // namespace rabbitstudio
