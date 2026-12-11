#include "rabbitstudio/ui/studio_controller.hpp"

#include <chrono>
#include <cmath>

namespace rabbitstudio {

StudioController::StudioController()
    : owned_live_stream_session_(std::make_unique<WindowsLiveStreamSession>()),
      live_stream_session_(owned_live_stream_session_.get()) {}

StudioController::StudioController(IOutputTarget& stream_target) noexcept : output_engine_(stream_target) {}

StudioController::StudioController(IOutputTarget& stream_target,
                                   ILiveStreamSession& live_stream_session) noexcept
    : output_engine_(stream_target), live_stream_session_(&live_stream_session) {}

StudioController::~StudioController() {
    if (stream_thread_.joinable() || streaming()) {
        (void)stop_stream(OutputId{1});
    }
    (void)stop_recording();
}

Result<void> StudioController::new_project() {
    project_ = Project{};
    project_.display_name = "Untitled Project";
    project_.scenes.push_back(Scene{SceneId::generate(), "Main Scene", {}});
    project_.scenes.push_back(Scene{SceneId::generate(), "Starting Soon", {}});
    project_.scenes.push_back(Scene{SceneId::generate(), "Be Right Back", {}});
    project_.scenes.push_back(Scene{SceneId::generate(), "Ending", {}});
    active_scene_ = project_.scenes.front().id;
    project_path_.clear();
    recording_state_ = RecordingState::Stopped;
    streaming_.store(false, std::memory_order_release);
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
    streaming_.store(false, std::memory_order_release);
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
    const auto current_state = recording_state_.load(std::memory_order_acquire);
    if (current_state == RecordingState::Running || current_state == RecordingState::Starting) {
        return {};
    }
    if (recording_thread_.joinable()) {
        recording_thread_.request_stop();
        recording_thread_.join();
    }

    {
        std::scoped_lock lock(recording_mutex_);
        recording_error_.clear();
        recording_frames_written_ = 0;
    }

    auto config = WindowsDisplayRecordingConfig{};
    config.capture = CaptureConfig::test_1080p60();
    config.encoder = EncoderConfig::test_h264_1080p60();
    config.output_path = recording_output_path_;
    config.desktop_audio_device_id = desktop_audio_device_id_;
    config.microphone_device_id = microphone_device_id_;
    config.capture_target = capture_target_;
    config.desktop_audio_gain = desktop_audio_gain_;
    config.microphone_gain = microphone_gain_;
    config.desktop_audio_muted = desktop_audio_muted_;
    config.microphone_muted = microphone_muted_;
    config.duration = std::chrono::hours{24};

    auto result = output_engine_.start_recording(config.encoder);
    if (!result.has_value()) {
        recording_state_.store(RecordingState::Failed, std::memory_order_release);
        return result;
    }

    recording_state_.store(RecordingState::Running, std::memory_order_release);
    recording_thread_ = std::jthread([this, config](std::stop_token stop_token) {
        WindowsDisplayRecordingSession session;
        const auto recording_result = session.run(config, stop_token);
        const auto stopped_by_user = stop_token.stop_requested() ||
                                     recording_state_.load(std::memory_order_acquire) == RecordingState::Stopping;
        {
            std::scoped_lock lock(recording_mutex_);
            if (recording_result.has_value()) {
                recording_frames_written_ = recording_result.value();
            } else if (!stopped_by_user) {
                recording_error_ = recording_result.error().message;
            }
        }
        recording_state_.store(recording_result.has_value() || stopped_by_user ? RecordingState::Stopped
                                                                                : RecordingState::Failed,
                               std::memory_order_release);
    });
    return {};
}

Result<void> StudioController::stop_recording() {
    if (recording_state_.load(std::memory_order_acquire) == RecordingState::Stopped &&
        !recording_thread_.joinable()) {
        return {};
    }
    recording_state_.store(RecordingState::Stopping, std::memory_order_release);
    auto result = output_engine_.stop_recording();
    if (recording_thread_.joinable()) {
        recording_thread_.request_stop();
        recording_thread_.join();
    }
    {
        std::scoped_lock lock(recording_mutex_);
        if (!recording_error_.empty()) {
            result = Error{ErrorCode::Internal, recording_error_};
        }
    }
    recording_state_.store(result.has_value() ? RecordingState::Stopped : RecordingState::Failed,
                           std::memory_order_release);
    return result;
}

Result<void> StudioController::set_recording_output_folder(const std::filesystem::path& folder) {
    if (folder.empty()) {
        return Error{ErrorCode::InvalidArgument, "Recording output folder must not be empty"};
    }
    recording_output_path_ = folder / "rabbitstudio-recording.mp4";
    return {};
}

Result<void> StudioController::set_audio_device_ids(std::string desktop_device_id,
                                                    std::string microphone_device_id) {
    desktop_audio_device_id_ = std::move(desktop_device_id);
    microphone_device_id_ = std::move(microphone_device_id);
    stream_config_.desktop_audio_device_id = desktop_audio_device_id_;
    stream_config_.microphone_device_id = microphone_device_id_;
    return {};
}

Result<void> StudioController::set_desktop_audio_mix(float gain, bool muted) {
    if (!std::isfinite(gain) || gain < 0.0F || gain > 4.0F) {
        return Error{ErrorCode::InvalidArgument, "Desktop audio gain must be between 0 and 4"};
    }
    desktop_audio_gain_ = gain;
    desktop_audio_muted_ = muted;
    stream_config_.desktop_audio_gain = gain;
    stream_config_.desktop_audio_muted = muted;
    return {};
}

Result<void> StudioController::set_microphone_audio_mix(float gain, bool muted) {
    if (!std::isfinite(gain) || gain < 0.0F || gain > 4.0F) {
        return Error{ErrorCode::InvalidArgument, "Microphone gain must be between 0 and 4"};
    }
    microphone_gain_ = gain;
    microphone_muted_ = muted;
    stream_config_.microphone_gain = gain;
    stream_config_.microphone_muted = muted;
    return {};
}

Result<SceneId> StudioController::add_scene(std::string name) {
    if (name.empty()) return Error{ErrorCode::InvalidArgument, "Scene name must not be empty"};
    Scene scene{SceneId::generate(), std::move(name), {}};
    project_.scenes.push_back(scene);
    return scene.id;
}

Result<void> StudioController::set_capture_target(CaptureTargetKind kind, std::uint64_t native_id) {
    if (kind == CaptureTargetKind::Window && native_id == 0) {
        return Error{ErrorCode::InvalidArgument, "A valid native window is required"};
    }
    capture_target_ = CaptureTarget{kind, native_id};
    stream_config_.capture_target = capture_target_;
    stream_config_.desktop_audio_gain = desktop_audio_gain_;
    stream_config_.microphone_gain = microphone_gain_;
    stream_config_.desktop_audio_muted = desktop_audio_muted_;
    stream_config_.microphone_muted = microphone_muted_;
    return {};
}

Result<void> StudioController::configure_stream(const OutputConfig& config) {
    if (config.kind != OutputKind::RtmpStream || config.endpoint.empty() || config.stream_key.empty()) {
        return Error{ErrorCode::InvalidArgument, "A stream server and stream key are required"};
    }
    stream_config_ = config;
    stream_config_.stream_key = config.stream_key;
    stream_config_.desktop_audio_device_id = desktop_audio_device_id_;
    stream_config_.microphone_device_id = microphone_device_id_;
    stream_config_.capture_target = capture_target_;
    stream_config_.desktop_audio_gain = desktop_audio_gain_;
    stream_config_.microphone_gain = microphone_gain_;
    stream_config_.desktop_audio_muted = desktop_audio_muted_;
    stream_config_.microphone_muted = microphone_muted_;
    if (!stream_config_.audio.has_value()) {
        FfmpegAacEncoder audio_encoder;
        auto opened = audio_encoder.open(48000, 2, 160000);
        if (!opened.has_value()) {
            return opened.error();
        }
        auto audio_config = audio_encoder.codec_config();
        if (!audio_config.has_value()) {
            return audio_config.error();
        }
        stream_config_.audio = audio_config.value();
    }
    if (!stream_config_.video.has_value()) {
        FfmpegH264Encoder video_encoder;
        auto opened = video_encoder.open(stream_config_.encoder);
        if (!opened.has_value()) {
            return opened.error();
        }
        auto video_config = video_encoder.codec_config();
        if (!video_config.has_value()) {
            return video_config.error();
        }
        stream_config_.video = video_config.value();
    }
    stream_error_.clear();
    return {};
}

Result<void> StudioController::start_stream(OutputId id) {
    if (id == OutputId{}) {
        return Error{ErrorCode::InvalidArgument, "A valid output id is required"};
    }
    if (streaming()) return {};
    auto result = stream_config_.stream_key.empty()
        ? Result<void>(Error{ErrorCode::InvalidArgument,
                             "Configure a provider server and stream key in Settings first"})
        : (live_stream_session_ != nullptr
               ? live_stream_session_->start(stream_config_, output_engine_)
               : output_engine_.start_stream(stream_config_));
    if (result.has_value()) {
        streaming_.store(true, std::memory_order_release);
        {
            std::scoped_lock lock(stream_mutex_);
            stream_error_.clear();
        }
        if (live_stream_session_ != nullptr) {
            stream_thread_ = std::jthread([this](std::stop_token stop_token) {
                const auto run_result = live_stream_session_->run(stop_token);
                if (!run_result.has_value()) {
                    std::scoped_lock lock(stream_mutex_);
                    stream_error_ = run_result.error().message;
                }
                streaming_.store(false, std::memory_order_release);
            });
        }
    } else {
        std::scoped_lock lock(stream_mutex_);
        stream_error_ = result.error().message;
    }
    return result;
}

Result<void> StudioController::stop_stream(OutputId id) {
    if (id == OutputId{}) {
        return Error{ErrorCode::InvalidArgument, "A valid output id is required"};
    }
    if (stream_thread_.joinable()) {
        stream_thread_.request_stop();
        stream_thread_.join();
    }
    auto result = output_engine_.stop_stream();
    if (result.has_value()) {
        streaming_.store(false, std::memory_order_release);
    } else {
        std::scoped_lock lock(stream_mutex_);
        stream_error_ = result.error().message;
    }
    return result;
}

std::string StudioController::recording_error() const {
    std::scoped_lock lock(recording_mutex_);
    return recording_error_;
}

std::string StudioController::stream_error() const {
    std::scoped_lock lock(stream_mutex_);
    return stream_error_;
}

}  // namespace rabbitstudio
