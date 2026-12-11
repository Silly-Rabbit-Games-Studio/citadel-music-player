#include <gtest/gtest.h>

#include "rabbitstudio/release/acceptance.hpp"

namespace rabbitstudio {

TEST(FullPipelineTest, AcceptanceReportsReferenceAndMissingGatesExplicitly) {
    const auto report = ReleaseAcceptance::run(AcceptanceProfile::standard_1080p60());

    EXPECT_TRUE(report.passed("headless_boot"));
    EXPECT_TRUE(report.passed("project_save_load"));
    EXPECT_TRUE(report.passed("reference_preview"));
    EXPECT_TRUE(report.passed("native_audio"));
    EXPECT_TRUE(report.passed("real_hardware_encoder"));
    EXPECT_TRUE(report.passed("real_stream_output"));
    EXPECT_TRUE(report.passed("native_capture"));
    EXPECT_TRUE(report.passed("real_recording"));
    EXPECT_FALSE(report.passed("release_ready"));
}

}  // namespace rabbitstudio
