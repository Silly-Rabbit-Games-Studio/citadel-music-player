#include <filesystem>
#include <chrono>
#include <thread>

#include <gtest/gtest.h>

#include "rabbitstudio/ui/studio_controller.hpp"
#include "rabbitstudio/output/live_stream_session.hpp"

namespace rabbitstudio {

namespace {

class CapturingStreamTarget final : public IOutputTarget {
public:
    Result<void> open(const OutputConfig& config) override {
        opened_config = config;
        return {};
    }
    Result<void> push(const EncodedPacket&) override { return {}; }
    Result<void> push_live(const LiveMediaPacket&) override { return {}; }
    Result<void> finish() override { return {}; }

    std::optional<OutputConfig> opened_config;
};

class WaitingLiveStreamSession final : public ILiveStreamSession {
public:
    Result<void> start(const OutputConfig& config, OutputEngine& output) override {
        started = true;
        return output.start_stream(config);
    }
    Result<void> run(std::stop_token stop_token) override {
        while (!stop_token.stop_requested()) {
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
        stopped = true;
        return {};
    }
    bool started{false};
    bool stopped{false};
};

}  // namespace

TEST(StudioControllerTest, NewProjectCreatesAStartingScene) {
    StudioController controller;

    ASSERT_TRUE(controller.new_project().has_value());

    ASSERT_EQ(controller.project().scenes.size(), 4u);
    EXPECT_EQ(controller.project().scenes[0].name, "Main Scene");
    EXPECT_EQ(controller.project().scenes[1].name, "Starting Soon");
    EXPECT_EQ(controller.project().scenes[2].name, "Be Right Back");
    EXPECT_EQ(controller.project().scenes[3].name, "Ending");
    EXPECT_EQ(controller.active_scene(), controller.project().scenes.front().id);
}

TEST(StudioControllerTest, AStarterSceneCanBeActivatedForSwitching) {
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());

    ASSERT_TRUE(controller.activate_scene(controller.project().scenes[2].id).has_value());

    EXPECT_EQ(controller.active_scene(), controller.project().scenes[2].id);
}

TEST(StudioControllerTest, StartingAndStoppingRecordingUpdatesOutputState) {
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());

    ASSERT_TRUE(controller.start_recording().has_value());
    EXPECT_EQ(controller.recording_state(), RecordingState::Running);
    ASSERT_TRUE(controller.stop_recording().has_value());
    EXPECT_EQ(controller.recording_state(), RecordingState::Stopped);
}

TEST(StudioControllerTest, RecordingUsesAnMp4OutputPath) {
    StudioController controller;

    EXPECT_FALSE(controller.recording_output_path().empty());
    EXPECT_EQ(controller.recording_output_path().extension(), ".mp4");
}

TEST(StudioControllerTest, RecordingOutputFolderUpdatesTheManagedMp4Path) {
    StudioController controller;
    const auto folder = std::filesystem::temp_directory_path() / "rabbitstudio-recordings";

    ASSERT_TRUE(controller.set_recording_output_folder(folder).has_value());

    EXPECT_EQ(controller.recording_output_path(), folder / "rabbitstudio-recording.mp4");
}

TEST(StudioControllerTest, RecordingOutputFolderRejectsAnEmptyPath) {
    StudioController controller;

    const auto result = controller.set_recording_output_folder({});

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(StudioControllerTest, StreamConfigurationRequiresAServerAndKey) {
    StudioController controller;
    OutputConfig config;
    config.kind = OutputKind::RtmpStream;
    config.encoder = EncoderConfig::test_h264_1080p60();

    EXPECT_FALSE(controller.configure_stream(config).has_value());

    config.endpoint = "rtmps://provider.example/live";
    config.stream_key = "test-key";
    ASSERT_TRUE(controller.configure_stream(config).has_value());
    EXPECT_TRUE(controller.stream_error().empty());
}

TEST(StudioControllerTest, StartingStreamSuppliesInitializedAacConfiguration) {
    CapturingStreamTarget target;
    WaitingLiveStreamSession session;
    StudioController controller(target, session);
    OutputConfig config;
    config.kind = OutputKind::RtmpStream;
    config.encoder = EncoderConfig::test_h264_1080p60();
    config.endpoint = "rtmps://provider.example/live";
    config.stream_key = "test-key";

    ASSERT_TRUE(controller.set_audio_device_ids("desktop-device", "microphone-device").has_value());

    ASSERT_TRUE(controller.configure_stream(config).has_value());
    ASSERT_TRUE(controller.start_stream(OutputId::generate()).has_value());

    ASSERT_TRUE(target.opened_config.has_value());
    ASSERT_TRUE(target.opened_config->audio.has_value());
    ASSERT_TRUE(target.opened_config->video.has_value());
    EXPECT_EQ(target.opened_config->audio->sample_rate, 48000u);
    EXPECT_EQ(target.opened_config->audio->channels, 2u);
    EXPECT_FALSE(target.opened_config->audio->extradata.empty());
    EXPECT_EQ(target.opened_config->video->width, 1920u);
    EXPECT_EQ(target.opened_config->video->height, 1080u);
    EXPECT_FALSE(target.opened_config->video->extradata.empty());
    EXPECT_EQ(target.opened_config->desktop_audio_device_id, "desktop-device");
    EXPECT_EQ(target.opened_config->microphone_device_id, "microphone-device");
    EXPECT_TRUE(session.started);
    ASSERT_TRUE(controller.stop_stream(OutputId::generate()).has_value());
    EXPECT_TRUE(session.stopped);
}

TEST(StudioControllerTest, StartingStreamUsesEditedMixerLevels) {
    CapturingStreamTarget target;
    WaitingLiveStreamSession session;
    StudioController controller(target, session);
    OutputConfig config;
    config.kind = OutputKind::RtmpStream;
    config.encoder = EncoderConfig::test_h264_1080p60();
    config.endpoint = "rtmps://provider.example/live";
    config.stream_key = "test-key";

    ASSERT_TRUE(controller.set_desktop_audio_mix(0.35F, true).has_value());
    ASSERT_TRUE(controller.set_microphone_audio_mix(1.25F, false).has_value());
    ASSERT_TRUE(controller.configure_stream(config).has_value());
    ASSERT_TRUE(controller.start_stream(OutputId::generate()).has_value());

    ASSERT_TRUE(target.opened_config.has_value());
    EXPECT_FLOAT_EQ(target.opened_config->desktop_audio_gain, 0.35F);
    EXPECT_TRUE(target.opened_config->desktop_audio_muted);
    EXPECT_FLOAT_EQ(target.opened_config->microphone_gain, 1.25F);
    EXPECT_FALSE(target.opened_config->microphone_muted);
    ASSERT_TRUE(controller.stop_stream(OutputId::generate()).has_value());
}

TEST(StudioControllerTest, StartingStreamUsesTheSelectedNativeWindow) {
    CapturingStreamTarget target;
    WaitingLiveStreamSession session;
    StudioController controller(target, session);
    OutputConfig config;
    config.kind = OutputKind::RtmpStream;
    config.encoder = EncoderConfig::test_h264_1080p60();
    config.endpoint = "rtmps://provider.example/live";
    config.stream_key = "test-key";

    ASSERT_TRUE(controller.set_capture_target(CaptureTargetKind::Window, 4242).has_value());
    ASSERT_TRUE(controller.configure_stream(config).has_value());
    ASSERT_TRUE(controller.start_stream(OutputId::generate()).has_value());

    ASSERT_TRUE(target.opened_config.has_value());
    EXPECT_EQ(target.opened_config->capture_target.kind, CaptureTargetKind::Window);
    EXPECT_EQ(target.opened_config->capture_target.native_id, 4242u);
    ASSERT_TRUE(controller.stop_stream(OutputId::generate()).has_value());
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
