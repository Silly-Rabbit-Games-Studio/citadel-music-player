#pragma once

#include <cstdint>
#include <deque>
#include <optional>

#include "rabbitstudio/audio/wasapi_capture.hpp"

namespace rabbitstudio {

class LiveAudioMixer final {
public:
    LiveAudioMixer(std::uint32_t sample_rate, std::uint16_t channels);

    Result<void> push_desktop(const AudioCaptureChunk& chunk);
    Result<void> push_microphone(const AudioCaptureChunk& chunk);
    Result<void> set_desktop_mix(float gain, bool muted);
    Result<void> set_microphone_mix(float gain, bool muted);
    std::optional<AudioCaptureChunk> take_available();

private:
    Result<void> append_normalized(const AudioCaptureChunk& chunk, std::deque<float>& destination);

    std::uint32_t sample_rate_{0};
    std::uint16_t channels_{0};
    std::deque<float> desktop_;
    std::deque<float> microphone_;
    std::uint64_t desktop_timestamp_ns_{0};
    bool has_desktop_timestamp_{false};
    float desktop_gain_{1.0F};
    float microphone_gain_{1.0F};
    bool desktop_muted_{false};
    bool microphone_muted_{false};
};

}  // namespace rabbitstudio
