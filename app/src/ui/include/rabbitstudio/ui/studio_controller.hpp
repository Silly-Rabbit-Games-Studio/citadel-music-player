#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <memory>
#include <string>
#include <thread>

#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"
#include "rabbitstudio/output/output_engine.hpp"
#include "rabbitstudio/output/live_stream_session.hpp"
#include "rabbitstudio/output/windows_display_recording.hpp"
#include "rabbitstudio/project/model.hpp"
#include "rabbitstudio/project/project_store.hpp"

namespace rabbitstudio {

enum class RecordingState { Stopped, Starting, Running, Stopping, Failed };

class StudioController {
public:
    StudioController();
    explicit StudioController(IOutputTarget& stream_target) noexcept;
    StudioController(IOutputTarget& stream_target, ILiveStreamSession& live_stream_session) noexcept;
    ~StudioController();

    Result<void> new_project();
    Result<void> open_project(const std::filesystem::path& path);
    Result<void> save_project();
    Result<void> save_project(const std::filesystem::path& path);
    Result<void> activate_scene(SceneId id);
    Result<void> start_recording();
    Result<void> stop_recording();
    Result<void> set_recording_output_folder(const std::filesystem::path& folder);
    Result<void> set_audio_device_ids(std::string desktop_device_id, std::string microphone_device_id);
    Result<void> set_desktop_audio_mix(float gain, bool muted);
    Result<void> set_microphone_audio_mix(float gain, bool muted);
    Result<SceneId> add_scene(std::string name);
    Result<void> set_capture_target(CaptureTargetKind kind, std::uint64_t native_id);
    Result<void> configure_stream(const OutputConfig& config);
    Result<void> start_stream(OutputId id);
    Result<void> stop_stream(OutputId id);

    const Project& project() const noexcept { return project_; }
    SceneId active_scene() const noexcept { return active_scene_; }
    RecordingState recording_state() const noexcept { return recording_state_.load(std::memory_order_acquire); }
    bool streaming() const noexcept { return streaming_.load(std::memory_order_acquire); }
    const std::filesystem::path& project_path() const noexcept { return project_path_; }
    const std::filesystem::path& recording_output_path() const noexcept { return recording_output_path_; }
    CaptureTarget capture_target() const noexcept { return capture_target_; }
    std::string recording_error() const;
    std::string stream_error() const;

private:
    ProjectStore project_store_;
    Project project_{};
    std::filesystem::path project_path_;
    std::filesystem::path recording_output_path_{"recordings/rabbitstudio-recording.mp4"};
    std::string desktop_audio_device_id_;
    std::string microphone_device_id_;
    CaptureTarget capture_target_{};
    float desktop_audio_gain_{1.0F};
    float microphone_gain_{1.0F};
    bool desktop_audio_muted_{false};
    bool microphone_muted_{false};
    SceneId active_scene_{};
    OutputEngine output_engine_;
    std::unique_ptr<ILiveStreamSession> owned_live_stream_session_;
    ILiveStreamSession* live_stream_session_{nullptr};
    std::jthread stream_thread_;
    mutable std::mutex stream_mutex_;
    std::jthread recording_thread_;
    mutable std::mutex recording_mutex_;
    std::string recording_error_;
    std::uint64_t recording_frames_written_{0};
    OutputConfig stream_config_{};
    std::string stream_error_;
    std::atomic<RecordingState> recording_state_{RecordingState::Stopped};
    std::atomic<bool> streaming_{false};
};

}  // namespace rabbitstudio
