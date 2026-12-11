#include <chrono>
#include <stop_token>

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

TEST(DisplayRecordingSessionTest, HonorsAStopTokenBeforeStartingNativeCapture) {
    WindowsDisplayRecordingSession session;
    WindowsDisplayRecordingConfig config;
    config.output_path = "rabbitstudio-recording.mp4";
    config.duration = std::chrono::milliseconds{100};
    std::stop_source stop_source;
    stop_source.request_stop();

    const auto result = session.run(config, stop_source.get_token());

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Internal);
}

}  // namespace
}  // namespace rabbitstudio
