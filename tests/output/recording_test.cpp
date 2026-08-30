#include <array>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "rabbitstudio/output/muxer.hpp"
#include "rabbitstudio/output/output_target.hpp"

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

}  // namespace rabbitstudio
