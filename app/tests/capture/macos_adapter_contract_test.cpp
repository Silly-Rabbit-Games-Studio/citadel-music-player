#include <gtest/gtest.h>

#include "rabbitstudio/capture/macos_adapters.hpp"

namespace rabbitstudio {

TEST(MacAdapterContractTest, MissingScreenPermissionIsRecoverable) {
    FramePool pool(2, 4 * 4 * 4);
    MacScreenCapture source(pool);

    const auto result = source.start(CaptureConfig::test_1080p60(4, 4));

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
    EXPECT_EQ(source.status().kind, SourceStatusKind::PermissionRequired);
}

}  // namespace rabbitstudio
