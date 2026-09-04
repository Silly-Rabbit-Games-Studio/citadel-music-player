#pragma once

#include <memory>
#include <span>
#include <cstdint>
#include <string_view>
#include <vector>

#include "rabbitstudio/audio/device_discovery.hpp"

namespace rabbitstudio {

struct AudioActivity {
    float peak{0.0F};
    float rms{0.0F};
    bool silent{true};
};

AudioActivity measure_audio_activity(std::span<const float> samples) noexcept;

struct AudioCaptureChunk {
    std::uint32_t sample_rate{0};
    std::uint16_t channels{0};
    std::uint64_t timestamp_ns{0};
    std::vector<float> samples;
};

class WindowsWasapiCapture final {
public:
    WindowsWasapiCapture();
    ~WindowsWasapiCapture();
    WindowsWasapiCapture(const WindowsWasapiCapture&) = delete;
    WindowsWasapiCapture& operator=(const WindowsWasapiCapture&) = delete;

    Result<void> open_default(AudioDeviceKind kind);
    Result<void> open_device(AudioDeviceKind kind, std::string_view device_id);
    Result<AudioCaptureChunk> read_available();
    Result<void> close();
    bool active() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
