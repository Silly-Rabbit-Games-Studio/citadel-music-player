#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "rabbitstudio/output/replay_buffer.hpp"

namespace rabbitstudio {
namespace {

EncodedPacket packet(std::uint64_t timestamp, std::size_t bytes) {
    EncodedPacket value;
    value.timestamp_ns = timestamp;
    value.payload_size = bytes;
    for (std::size_t index = 0; index < bytes; ++index) {
        value.payload[index] = std::byte{static_cast<unsigned char>(index)};
    }
    return value;
}

}  // namespace

TEST(ReplayBufferTest, OldestPacketsAreDroppedAtTheByteLimit) {
    ReplayBuffer buffer(4, 8);
    buffer.push(packet(1, 4));
    buffer.push(packet(2, 4));
    buffer.push(packet(3, 4));

    EXPECT_EQ(buffer.packet_count(), 2u);
    EXPECT_EQ(buffer.buffered_bytes(), 8u);
    EXPECT_EQ(buffer.oldest_timestamp_ns(), 2u);
}

TEST(ReplayBufferTest, SaveLastWritesARecordingPath) {
    ReplayBuffer buffer(4, 64);
    buffer.push(packet(0, 4));
    buffer.push(packet(1000000000, 4));
    const auto path = std::filesystem::temp_directory_path() / "rabbitstudio-replay-test.mkv";
    std::filesystem::remove(path);

    const auto result = buffer.save_last(std::chrono::seconds{2}, path);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value(), path);
    EXPECT_TRUE(std::filesystem::exists(path));
    std::filesystem::remove(path);
}

}  // namespace rabbitstudio
