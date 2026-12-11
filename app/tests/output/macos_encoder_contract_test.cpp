#include <gtest/gtest.h>

#include "rabbitstudio/output/macos_encoder.hpp"

namespace rabbitstudio {

TEST(MacEncoderContractTest, VideoToolboxBoundaryIsExplicit) {
    MacVideoToolboxEncoder encoder;

    const auto result = encoder.open(EncoderConfig::test_h264_1080p60());

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Unsupported);
}

}  // namespace rabbitstudio
