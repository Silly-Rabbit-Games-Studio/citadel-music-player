#include <gtest/gtest.h>

#include "rabbitstudio/capture/capture_source.hpp"

namespace rabbitstudio {

TEST(CaptureContractTest, InvalidConfigurationIsRejected) {
    FramePool pool(2, 64);
    SyntheticVideoSource source(pool);

    const auto result = source.start(CaptureConfig::test_1080p60(0, 4));
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(CaptureContractTest, FramePoolExhaustionReportsDegradedStatus) {
    FramePool pool(1, 4 * 4 * 4);
    SyntheticVideoSource source(pool);
    ASSERT_TRUE(source.start(CaptureConfig::test_1080p60(4, 4)).has_value());

    const auto frame = source.acquire_frame();
    ASSERT_TRUE(frame.has_value());
    EXPECT_FALSE(source.acquire_frame().has_value());
    EXPECT_EQ(source.status().kind, SourceStatusKind::Degraded);
}

}  // namespace rabbitstudio
