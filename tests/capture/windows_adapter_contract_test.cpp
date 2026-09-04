#include <gtest/gtest.h>

#include "rabbitstudio/capture/windows_adapters.hpp"

namespace rabbitstudio {

TEST(WindowsAdapterContractTest, InvalidDisplayConfigurationIsRejected) {
    FramePool pool(2, 1920u * 1080u * 4u);
    WindowsGraphicsCaptureSource source(pool);

    const auto result = source.start(CaptureConfig::test_1080p60(0, 1080));

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
    EXPECT_EQ(source.status().kind, SourceStatusKind::Stopped);
}

TEST(WindowsAdapterContractTest, StopReturnsToStoppedState) {
    FramePool pool(2, 64 * 64 * 4);
    WindowsGraphicsCaptureSource source(pool);

    ASSERT_TRUE(source.stop().has_value());

    EXPECT_EQ(source.status().kind, SourceStatusKind::Stopped);
    EXPECT_FALSE(source.acquire_frame().has_value());
}

TEST(WindowsAdapterContractTest, WindowCaptureRejectsAnEmptyNativeWindowId) {
    FramePool pool(2, 64 * 64 * 4);
    WindowsGraphicsCaptureSource source(pool);

    const auto result = source.set_target(CaptureTarget{CaptureTargetKind::Window, 0});

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

}  // namespace rabbitstudio
