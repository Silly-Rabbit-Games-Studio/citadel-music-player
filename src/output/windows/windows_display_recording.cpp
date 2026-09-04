#include "rabbitstudio/output/windows_display_recording.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <limits>
#include <thread>

#include "rabbitstudio/audio/live_audio_mixer.hpp"
#include "rabbitstudio/audio/wasapi_capture.hpp"
#include "rabbitstudio/capture/windows_adapters.hpp"
#include "rabbitstudio/output/windows_media_foundation_recorder.hpp"
#include "rabbitstudio/runtime/frame_pool.hpp"

namespace rabbitstudio {
namespace {

bool is_mp4_path(const std::filesystem::path& path) {
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return extension == ".mp4";
}

std::size_t required_frame_bytes(const CaptureConfig& config) {
    const auto pixels = static_cast<std::uint64_t>(config.width) * config.height;
    if (pixels == 0 || pixels > std::numeric_limits<std::size_t>::max() / 4u) {
        return 0;
    }
    return static_cast<std::size_t>(pixels * 4u);
}

}  // namespace

Result<std::uint64_t> WindowsDisplayRecordingSession::run(const WindowsDisplayRecordingConfig& config,
                                                          std::stop_token stop_token) {
    if (config.output_path.empty() || !is_mp4_path(config.output_path)) {
        return Error{ErrorCode::InvalidArgument, "Display recording requires a non-empty .mp4 output path"};
    }
    if (config.duration <= std::chrono::milliseconds::zero()) {
        return Error{ErrorCode::InvalidArgument, "Display recording duration must be positive"};
    }
    if (config.capture.width == 0 || config.capture.height == 0 || config.capture.frames_per_second == 0 ||
        config.capture.format != PixelFormat::Bgra8) {
        return Error{ErrorCode::InvalidArgument, "Display capture dimensions, frame rate, and format are invalid"};
    }
    if (config.capture.width != config.encoder.width || config.capture.height != config.encoder.height ||
        config.capture.frames_per_second != config.encoder.frames_per_second) {
        return Error{ErrorCode::InvalidArgument, "Capture and encoder dimensions and frame rate must match"};
    }
    if (stop_token.stop_requested()) {
        return Error{ErrorCode::Internal, "Display recording was stopped before native capture started"};
    }

#if !defined(_WIN32)
    return Error{ErrorCode::Unsupported, "Primary display recording is only available on Windows"};
#else
    const auto bytes_per_frame = required_frame_bytes(config.capture);
    if (bytes_per_frame == 0) {
        return Error{ErrorCode::InvalidArgument, "Display capture frame size is too large"};
    }

    FramePool pool(3, bytes_per_frame);
    WindowsGraphicsCaptureSource source(pool);
    auto result = source.set_target(config.capture_target);
    if (!result.has_value()) {
        return result.error();
    }
    result = source.start(config.capture);
    if (!result.has_value()) {
        return result.error();
    }

    WindowsMediaFoundationRecorder recorder;
    result = recorder.open(config.output_path, config.encoder);
    if (!result.has_value()) {
        (void)source.stop();
        return result.error();
    }

    WindowsWasapiCapture desktop_audio;
    result = config.desktop_audio_device_id.empty()
                 ? desktop_audio.open_default(AudioDeviceKind::Output)
                 : desktop_audio.open_device(AudioDeviceKind::Output, config.desktop_audio_device_id);
    if (!result.has_value()) {
        (void)recorder.finish();
        (void)source.stop();
        return result.error();
    }
    WindowsWasapiCapture microphone_audio;
    const bool microphone_active = (config.microphone_device_id.empty()
        ? microphone_audio.open_default(AudioDeviceKind::Input)
        : microphone_audio.open_device(AudioDeviceKind::Input, config.microphone_device_id)).has_value();
    LiveAudioMixer audio_mixer(48000, 2);
    result = audio_mixer.set_desktop_mix(config.desktop_audio_gain, config.desktop_audio_muted);
    if (!result.has_value()) {
        (void)microphone_audio.close(); (void)desktop_audio.close();
        (void)recorder.finish(); (void)source.stop();
        return result.error();
    }
    result = audio_mixer.set_microphone_mix(config.microphone_gain, config.microphone_muted);
    if (!result.has_value()) {
        (void)microphone_audio.close(); (void)desktop_audio.close();
        (void)recorder.finish(); (void)source.stop();
        return result.error();
    }

    const auto deadline = std::chrono::steady_clock::now() + config.duration;
    std::uint64_t frames_written = 0;
    while (!stop_token.stop_requested() && std::chrono::steady_clock::now() < deadline) {
        const auto frame = source.acquire_frame();
        bool handled_data = false;
        if (frame.has_value()) {
            result = recorder.push_bgra_frame(frame->lease.bytes(), frame->descriptor.timestamp_ns);
            if (!result.has_value()) break;
            ++frames_written;
            handled_data = true;
        }

        auto desktop = desktop_audio.read_available();
        if (!desktop.has_value()) {
            result = desktop.error();
            break;
        }
        if (!desktop.value().samples.empty()) {
            result = audio_mixer.push_desktop(desktop.value());
            if (!result.has_value()) break;
        }
        if (microphone_active) {
            auto microphone = microphone_audio.read_available();
            if (!microphone.has_value()) {
                result = microphone.error();
                break;
            }
            if (!microphone.value().samples.empty()) {
                result = audio_mixer.push_microphone(microphone.value());
                if (!result.has_value()) break;
            }
        }
        if (auto mixed = audio_mixer.take_available(); mixed.has_value()) {
            result = recorder.push_interleaved_audio(mixed->samples, mixed->timestamp_ns);
            if (!result.has_value()) break;
            handled_data = true;
        }
        if (!handled_data) std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }

    (void)microphone_audio.close();
    (void)desktop_audio.close();
    const auto finish_result = recorder.finish();
    const auto stop_result = source.stop();
    if (!result.has_value()) {
        return result.error();
    }
    if (!finish_result.has_value()) {
        return finish_result.error();
    }
    if (!stop_result.has_value()) {
        return stop_result.error();
    }
    if (frames_written == 0) {
        return Error{ErrorCode::Internal, "Primary display capture produced no frames before the deadline"};
    }
    return frames_written;
#endif
}

}  // namespace rabbitstudio
