#include <gtest/gtest.h>

#include "rabbitstudio/capture/linux_adapters.hpp"

namespace rabbitstudio {

TEST(LinuxAdapterContractTest, WaylandPermissionFailureIsStructured) {
    FramePool pool(2, 4 * 4 * 4);
    LinuxPipeWirePortalCapture source(pool);

    const auto result = source.start(CaptureConfig::test_1080p60(4, 4));

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
    EXPECT_EQ(source.status().kind, SourceStatusKind::PermissionRequired);
}

TEST(LinuxAdapterContractTest, X11CaptureReportsItsNativeBoundary) {
    FramePool pool(2, 4 * 4 * 4);
    LinuxX11Capture source(pool);

    const auto result = source.start(CaptureConfig::test_1080p60(4, 4));

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Unsupported);
}

}  // namespace rabbitstudio
