#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "rabbitstudio/output/muxer.hpp"
#include "rabbitstudio/output/output_target.hpp"
#include "rabbitstudio/output/windows_media_foundation_recorder.hpp"

namespace rabbitstudio {
namespace {

std::filesystem::path test_path(const char* name) {
    return std::filesystem::temp_directory_path() / name;
}

EncodedPacket packet(std::uint64_t timestamp) {
    EncodedPacket value;
    value.timestamp_ns = timestamp;
    value.payload_size = 4;
    value.payload[0] = std::byte{0x52};
    value.payload[1] = std::byte{0x53};
    value.payload[2] = std::byte{0x54};
    value.payload[3] = std::byte{0x44};
    return value;
}

}  // namespace

TEST(RecordingTest, MuxerWritesCleanCloseMarker) {
    const auto path = test_path("rabbitstudio-recording-test.mkv");
    std::filesystem::remove(path);

    MkvMuxer muxer;
    ASSERT_TRUE(muxer.open(path).has_value());
    ASSERT_TRUE(muxer.push(packet(100)).has_value());
    ASSERT_TRUE(muxer.finish().has_value());

    std::ifstream input(path, std::ios::binary);
    const std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    EXPECT_NE(contents.find("RABBITSTUDIO-MKV-REFERENCE"), std::string::npos);
    EXPECT_NE(contents.find("RABBITSTUDIO-CLEAN-CLOSE"), std::string::npos);
    EXPECT_FALSE(MkvMuxer::needs_recovery(path));
    input.close();
    std::filesystem::remove(path);
}

TEST(RecordingTest, IncompleteMuxerFileIsMarkedRecoverable) {
    const auto path = test_path("rabbitstudio-recording-recovery-test.mkv");
    std::filesystem::remove(path);

    {
        MkvMuxer muxer;
        ASSERT_TRUE(muxer.open(path).has_value());
        ASSERT_TRUE(muxer.push(packet(200)).has_value());
    }

    EXPECT_TRUE(MkvMuxer::needs_recovery(path));
    std::filesystem::remove(path);
}

TEST(RecordingTest, RtmpReconnectBackoffIsBounded) {
    RtmpOutput output;
    ASSERT_TRUE(output.open(OutputConfig::test_rtmp()).has_value());

    for (int attempt = 0; attempt < 20; ++attempt) {
        output.notify_transport_failure();
    }

    EXPECT_EQ(output.state(), RtmpState::Reconnecting);
    EXPECT_LE(output.reconnect_delay(), std::chrono::seconds{30});
}

TEST(RecordingTest, RtmpRejectsNonRtmpEndpointsBeforeConnecting) {
    RtmpOutput output;
    auto config = OutputConfig::test_rtmp();
    config.endpoint = "https://provider.example/live";
    config.stream_key = "test-key";

    const auto result = output.open(config);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(RecordingTest, NativeMediaFoundationRecorderWritesPlayableMp4) {
#if !defined(_WIN32)
    GTEST_SKIP() << "Media Foundation recording is Windows-only";
#else
    const auto path = test_path("rabbitstudio-native-recording-test.mp4");
    std::filesystem::remove(path);
    const auto config = EncoderConfig{VideoCodec::H264, 64, 64, 30, 1000, true};
    std::vector<std::byte> pixels(64u * 64u * 4u, std::byte{0x40});
    WindowsMediaFoundationRecorder recorder;

    ASSERT_TRUE(recorder.open(path, config).has_value());
    std::vector<float> audio(4800u * 2u, 0.0f);
    ASSERT_TRUE(recorder.push_bgra_frame(pixels, 0).has_value());
    ASSERT_TRUE(recorder.push_interleaved_audio(audio, 0).has_value());
    ASSERT_TRUE(recorder.push_bgra_frame(pixels, 33333333).has_value());
    ASSERT_TRUE(recorder.finish().has_value());

    std::ifstream input(path, std::ios::binary);
    const std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    ASSERT_GE(contents.size(), 12u);
    EXPECT_EQ(contents.substr(4, 4), "ftyp");
    input.close();
    std::filesystem::remove(path);
#endif
}

}  // namespace rabbitstudio
