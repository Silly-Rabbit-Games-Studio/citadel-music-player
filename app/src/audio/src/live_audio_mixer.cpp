#include "rabbitstudio/audio/live_audio_mixer.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace rabbitstudio {

LiveAudioMixer::LiveAudioMixer(std::uint32_t sample_rate, std::uint16_t channels)
    : sample_rate_(sample_rate), channels_(channels) {}

Result<void> LiveAudioMixer::append_normalized(const AudioCaptureChunk& chunk,
                                                std::deque<float>& destination) {
    if (sample_rate_ == 0 || channels_ == 0 || chunk.sample_rate == 0 || chunk.channels == 0 ||
        chunk.samples.size() % chunk.channels != 0) {
        return Error{ErrorCode::InvalidArgument, "Audio chunk format is invalid"};
    }
    const auto input_frames = chunk.samples.size() / chunk.channels;
    if (input_frames == 0) return {};
    const auto output_frames = std::max<std::size_t>(1, static_cast<std::size_t>(
        std::llround(static_cast<double>(input_frames) * sample_rate_ / chunk.sample_rate)));
    for (std::size_t frame = 0; frame < output_frames; ++frame) {
        const double position = output_frames == 1 ? 0.0
            : static_cast<double>(frame) * (input_frames - 1) / (output_frames - 1);
        const auto left = static_cast<std::size_t>(position);
        const auto right = std::min(left + 1, input_frames - 1);
        const auto fraction = static_cast<float>(position - left);
        for (std::uint16_t channel = 0; channel < channels_; ++channel) {
            const auto source_channel = chunk.channels == 1 ? 0u
                : std::min<std::uint16_t>(channel, static_cast<std::uint16_t>(chunk.channels - 1));
            const auto a = chunk.samples[left * chunk.channels + source_channel];
            const auto b = chunk.samples[right * chunk.channels + source_channel];
            destination.push_back(a + (b - a) * fraction);
        }
    }
    return {};
}

Result<void> LiveAudioMixer::push_desktop(const AudioCaptureChunk& chunk) {
    if (!has_desktop_timestamp_ && !chunk.samples.empty()) {
        desktop_timestamp_ns_ = chunk.timestamp_ns;
        has_desktop_timestamp_ = true;
    }
    return append_normalized(chunk, desktop_);
}

Result<void> LiveAudioMixer::push_microphone(const AudioCaptureChunk& chunk) {
    return append_normalized(chunk, microphone_);
}

Result<void> LiveAudioMixer::set_desktop_mix(float gain, bool muted) {
    if (!std::isfinite(gain) || gain < 0.0F || gain > 4.0F) {
        return Error{ErrorCode::InvalidArgument, "Desktop audio gain must be between 0 and 4"};
    }
    desktop_gain_ = gain;
    desktop_muted_ = muted;
    return {};
}

Result<void> LiveAudioMixer::set_microphone_mix(float gain, bool muted) {
    if (!std::isfinite(gain) || gain < 0.0F || gain > 4.0F) {
        return Error{ErrorCode::InvalidArgument, "Microphone gain must be between 0 and 4"};
    }
    microphone_gain_ = gain;
    microphone_muted_ = muted;
    return {};
}

std::optional<AudioCaptureChunk> LiveAudioMixer::take_available() {
    if (desktop_.empty() || !has_desktop_timestamp_) return std::nullopt;
    AudioCaptureChunk output;
    output.sample_rate = sample_rate_;
    output.channels = channels_;
    output.timestamp_ns = desktop_timestamp_ns_;
    output.samples.reserve(desktop_.size());
    while (!desktop_.empty()) {
        const auto desktop_sample = desktop_.front();
        desktop_.pop_front();
        float microphone_sample = 0.0F;
        if (!microphone_.empty()) {
            microphone_sample = microphone_.front();
            microphone_.pop_front();
        }
        const auto desktop_mixed = desktop_muted_ ? 0.0F : desktop_sample * desktop_gain_;
        const auto microphone_mixed = microphone_muted_ ? 0.0F : microphone_sample * microphone_gain_;
        output.samples.push_back(std::clamp(desktop_mixed + microphone_mixed, -1.0F, 1.0F));
    }
    has_desktop_timestamp_ = false;
    return output;
}

}  // namespace rabbitstudio
