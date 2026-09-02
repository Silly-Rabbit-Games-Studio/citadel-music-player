#include "rabbitstudio/output/windows_display_recording.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <limits>
#include <thread>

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

Result<std::uint64_t> WindowsDisplayRecordingSession::run(const WindowsDisplayRecordingConfig& config) {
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

#if !defined(_WIN32)
    return Error{ErrorCode::Unsupported, "Primary display recording is only available on Windows"};
#else
    const auto bytes_per_frame = required_frame_bytes(config.capture);
    if (bytes_per_frame == 0) {
        return Error{ErrorCode::InvalidArgument, "Display capture frame size is too large"};
    }

    FramePool pool(3, bytes_per_frame);
    WindowsGraphicsCaptureSource source(pool);
    auto result = source.start(config.capture);
    if (!result.has_value()) {
        return result.error();
    }

    WindowsMediaFoundationRecorder recorder;
    result = recorder.open(config.output_path, config.encoder);
    if (!result.has_value()) {
        (void)source.stop();
        return result.error();
    }

    const auto deadline = std::chrono::steady_clock::now() + config.duration;
    std::uint64_t frames_written = 0;
    while (std::chrono::steady_clock::now() < deadline) {
        const auto frame = source.acquire_frame();
        if (!frame.has_value()) {
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
            continue;
        }

        result = recorder.push_bgra_frame(frame->lease.bytes(), frame->descriptor.timestamp_ns);
        if (!result.has_value()) {
            (void)recorder.finish();
            (void)source.stop();
            return result.error();
        }
        ++frames_written;
    }

    const auto finish_result = recorder.finish();
    const auto stop_result = source.stop();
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
