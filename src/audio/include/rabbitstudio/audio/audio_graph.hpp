#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <memory>
#include <span>

#include "rabbitstudio/audio/audio_block.hpp"
#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

class AudioGraph {
public:
    static constexpr std::size_t kMaxSources = 16;
    static constexpr std::size_t kMaxSourceSamples = 8192;

    explicit AudioGraph(AudioConfig master_config) noexcept;

    Result<void> add_source(AudioSourceId id, AudioConfig config);
    Result<void> set_gain(AudioSourceId id, float gain);
    Result<void> set_mute(AudioSourceId id, bool muted);
    Result<void> set_sync_offset(AudioSourceId id, std::chrono::milliseconds offset);

    // These methods update preallocated source storage outside the real-time render path.
    Result<void> set_source_constant(AudioSourceId id, float value);
    Result<void> set_source_block(AudioSourceId id, std::span<const float> interleaved_samples);

    Result<void> render_block(AudioTimestamp timestamp, AudioBlock& output) const;

private:
    struct SourceState {
        bool active{false};
        AudioSourceId id{};
        AudioConfig config{};
        float gain{1.0F};
        bool muted{false};
        std::chrono::milliseconds sync_offset{};
        std::array<float, kMaxSourceSamples> samples{};
        std::size_t sample_count{0};
    };

    SourceState* find(AudioSourceId id) noexcept;
    const SourceState* find(AudioSourceId id) const noexcept;

    AudioConfig master_config_{};
    std::unique_ptr<SourceState[]> sources_;
};

// This is a capability boundary for the native Windows implementation. The
// graph itself remains platform-neutral and deterministic for tests.
Result<void> validate_wasapi_audio_config(const AudioConfig& config);

}  // namespace rabbitstudio
