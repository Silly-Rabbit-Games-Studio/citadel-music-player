#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>

#include "rabbitstudio/capture/capture_source.hpp"
#include "rabbitstudio/core/result.hpp"
#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

struct WindowsDisplayRecordingConfig {
    CaptureConfig capture{CaptureConfig::test_1080p60()};
    EncoderConfig encoder{EncoderConfig::test_h264_1080p60()};
    std::filesystem::path output_path;
    std::chrono::milliseconds duration{5000};
};

class WindowsDisplayRecordingSession final {
public:
    Result<std::uint64_t> run(const WindowsDisplayRecordingConfig& config);
};

}  // namespace rabbitstudio
