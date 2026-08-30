#include <filesystem>

#include <gtest/gtest.h>

#include "rabbitstudio/ui/studio_controller.hpp"

namespace rabbitstudio {

TEST(StudioControllerTest, NewProjectCreatesAStartingScene) {
    StudioController controller;

    ASSERT_TRUE(controller.new_project().has_value());

    ASSERT_EQ(controller.project().scenes.size(), 1u);
    EXPECT_EQ(controller.active_scene(), controller.project().scenes.front().id);
}

TEST(StudioControllerTest, StartingAndStoppingRecordingUpdatesOutputState) {
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());

    ASSERT_TRUE(controller.start_recording().has_value());
    EXPECT_EQ(controller.recording_state(), RecordingState::Running);
    ASSERT_TRUE(controller.stop_recording().has_value());
    EXPECT_EQ(controller.recording_state(), RecordingState::Stopped);
}

TEST(StudioControllerTest, SaveThenOpenRestoresTheProject) {
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    const auto path = std::filesystem::temp_directory_path() / "rabbitstudio-ui-test.rabbitstudio";
    std::filesystem::remove_all(path);

    ASSERT_TRUE(controller.save_project(path).has_value());
    StudioController reopened;
    ASSERT_TRUE(reopened.open_project(path).has_value());

    EXPECT_EQ(reopened.project().display_name, controller.project().display_name);
    EXPECT_EQ(reopened.project().scenes.front().id, controller.project().scenes.front().id);
    std::filesystem::remove_all(path);
}

}  // namespace rabbitstudio
