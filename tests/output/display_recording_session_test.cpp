#include <chrono>

#include <gtest/gtest.h>

#include "rabbitstudio/output/windows_display_recording.hpp"

namespace rabbitstudio {
namespace {

TEST(DisplayRecordingSessionTest, RejectsEmptyOutputPath) {
    WindowsDisplayRecordingSession session;
    WindowsDisplayRecordingConfig config;
    config.output_path.clear();
    config.duration = std::chrono::milliseconds{100};

    const auto result = session.run(config);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(DisplayRecordingSessionTest, RejectsNonMp4OutputPath) {
    WindowsDisplayRecordingSession session;
    WindowsDisplayRecordingConfig config;
    config.output_path = "rabbitstudio-recording.mkv";
    config.duration = std::chrono::milliseconds{100};

    const auto result = session.run(config);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(DisplayRecordingSessionTest, RejectsNonPositiveDuration) {
    WindowsDisplayRecordingSession session;
    WindowsDisplayRecordingConfig config;
    config.output_path = "rabbitstudio-recording.mp4";
    config.duration = std::chrono::milliseconds{0};

    const auto result = session.run(config);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

}  // namespace
}  // namespace rabbitstudio
