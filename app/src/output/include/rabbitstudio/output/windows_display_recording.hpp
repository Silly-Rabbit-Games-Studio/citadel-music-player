#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <stop_token>

#include "rabbitstudio/capture/capture_source.hpp"
#include "rabbitstudio/core/result.hpp"
#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

struct WindowsDisplayRecordingConfig {
    CaptureConfig capture{CaptureConfig::test_1080p60()};
    EncoderConfig encoder{EncoderConfig::test_h264_1080p60()};
    std::filesystem::path output_path;
    std::string desktop_audio_device_id;
    std::string microphone_device_id;
    CaptureTarget capture_target{};
    float desktop_audio_gain{1.0F};
    float microphone_gain{1.0F};
    bool desktop_audio_muted{false};
    bool microphone_muted{false};
    std::chrono::milliseconds duration{5000};
};

class WindowsDisplayRecordingSession final {
public:
    Result<std::uint64_t> run(const WindowsDisplayRecordingConfig& config,
                              std::stop_token stop_token = {});
};

}  // namespace rabbitstudio
