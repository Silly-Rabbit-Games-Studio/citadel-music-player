#pragma once

#include <filesystem>

#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"
#include "rabbitstudio/output/output_engine.hpp"
#include "rabbitstudio/project/model.hpp"
#include "rabbitstudio/project/project_store.hpp"

namespace rabbitstudio {

enum class RecordingState { Stopped, Starting, Running, Stopping, Failed };

class StudioController {
public:
    Result<void> new_project();
    Result<void> open_project(const std::filesystem::path& path);
    Result<void> save_project();
    Result<void> save_project(const std::filesystem::path& path);
    Result<void> activate_scene(SceneId id);
    Result<void> start_recording();
    Result<void> stop_recording();
    Result<void> start_stream(OutputId id);
    Result<void> stop_stream(OutputId id);

    const Project& project() const noexcept { return project_; }
    SceneId active_scene() const noexcept { return active_scene_; }
    RecordingState recording_state() const noexcept { return recording_state_; }
    bool streaming() const noexcept { return streaming_; }
    const std::filesystem::path& project_path() const noexcept { return project_path_; }

private:
    ProjectStore project_store_;
    Project project_{};
    std::filesystem::path project_path_;
    SceneId active_scene_{};
    OutputEngine output_engine_;
    RecordingState recording_state_{RecordingState::Stopped};
    bool streaming_{false};
};

}  // namespace rabbitstudio
