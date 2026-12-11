#include <gtest/gtest.h>

#include "rabbitstudio/capture/capture_source.hpp"

namespace rabbitstudio {

TEST(SyntheticSourceTest, FramesHaveMonotonicTimestamps) {
    FramePool pool(2, 4 * 4 * 4);
    SyntheticVideoSource source(pool);
    ASSERT_TRUE(source.start(CaptureConfig::test_1080p60(4, 4)).has_value());

    const auto first = source.acquire_frame();
    const auto second = source.acquire_frame();
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_LT(first->descriptor.timestamp_ns, second->descriptor.timestamp_ns);
}

TEST(SyntheticSourceTest, StopPreventsFurtherFrames) {
    FramePool pool(2, 4 * 4 * 4);
    SyntheticVideoSource source(pool);
    ASSERT_TRUE(source.start(CaptureConfig::test_1080p60(4, 4)).has_value());
    ASSERT_TRUE(source.stop().has_value());

    EXPECT_FALSE(source.acquire_frame().has_value());
    EXPECT_EQ(source.status().kind, SourceStatusKind::Stopped);
}

}  // namespace rabbitstudio
