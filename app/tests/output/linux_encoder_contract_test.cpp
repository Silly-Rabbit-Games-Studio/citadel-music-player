#include <gtest/gtest.h>

#include "rabbitstudio/output/linux_encoder.hpp"

namespace rabbitstudio {

TEST(LinuxEncoderContractTest, MissingVaapiDeviceIsReported) {
    LinuxVaapiEncoder encoder;

    const auto result = encoder.open(EncoderConfig::test_h264_1080p60());

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Unsupported);
}

}  // namespace rabbitstudio
