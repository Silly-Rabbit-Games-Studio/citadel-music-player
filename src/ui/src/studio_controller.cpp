#include "rabbitstudio/ui/studio_controller.hpp"

namespace rabbitstudio {

Result<void> StudioController::new_project() {
    project_ = Project{};
    project_.display_name = "Untitled Project";
    project_.scenes.push_back(Scene{SceneId::generate(), "Main Scene", {}});
    active_scene_ = project_.scenes.front().id;
    project_path_.clear();
    recording_state_ = RecordingState::Stopped;
    streaming_ = false;
    return {};
}

Result<void> StudioController::open_project(const std::filesystem::path& path) {
    auto result = project_store_.load(path);
    if (!result.has_value()) {
        return result.error();
    }
    project_ = result.value();
    project_path_ = path;
    active_scene_ = project_.scenes.empty() ? SceneId{} : project_.scenes.front().id;
    recording_state_ = RecordingState::Stopped;
    streaming_ = false;
    return {};
}

Result<void> StudioController::save_project() {
    if (project_path_.empty()) {
        return Error{ErrorCode::NotFound, "No project path has been selected"};
    }
    return project_store_.save_atomic(project_path_, project_);
}

Result<void> StudioController::save_project(const std::filesystem::path& path) {
    if (path.empty()) {
        return Error{ErrorCode::InvalidArgument, "Project path must not be empty"};
    }
    auto result = project_store_.save_atomic(path, project_);
    if (result.has_value()) {
        project_path_ = path;
    }
    return result;
}

Result<void> StudioController::activate_scene(SceneId id) {
    for (const auto& scene : project_.scenes) {
        if (scene.id == id) {
            active_scene_ = id;
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Scene was not found"};
}

Result<void> StudioController::start_recording() {
    if (recording_state_ == RecordingState::Running) {
        return {};
    }
    recording_state_ = RecordingState::Starting;
    auto result = output_engine_.start_recording(EncoderConfig::test_h264_1080p60());
    recording_state_ = result.has_value() ? RecordingState::Running : RecordingState::Failed;
    return result;
}

Result<void> StudioController::stop_recording() {
    if (recording_state_ == RecordingState::Stopped) {
        return {};
    }
    recording_state_ = RecordingState::Stopping;
    auto result = output_engine_.stop_recording();
    recording_state_ = result.has_value() ? RecordingState::Stopped : RecordingState::Failed;
    return result;
}

Result<void> StudioController::start_stream(OutputId id) {
    if (id == OutputId{}) {
        return Error{ErrorCode::InvalidArgument, "A valid output id is required"};
    }
    auto result = output_engine_.start_stream(EncoderConfig::test_h264_1080p60());
    if (result.has_value()) {
        streaming_ = true;
    }
    return result;
}

Result<void> StudioController::stop_stream(OutputId id) {
    if (id == OutputId{}) {
        return Error{ErrorCode::InvalidArgument, "A valid output id is required"};
    }
    auto result = output_engine_.stop_stream();
    if (result.has_value()) {
        streaming_ = false;
    }
    return result;
}

}  // namespace rabbitstudio
