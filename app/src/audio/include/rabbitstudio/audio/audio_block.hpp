#pragma once

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rabbitstudio {

using AudioTimestamp = std::chrono::microseconds;

struct AudioConfig {
    std::uint32_t sample_rate{48000};
    std::uint32_t channels{2};
    std::uint32_t frames_per_block{480};

    friend constexpr bool operator==(AudioConfig, AudioConfig) noexcept = default;
};

class AudioBlock {
public:
    explicit AudioBlock(AudioConfig config)
        : config_(config), samples_(static_cast<std::size_t>(config.frames_per_block) * config.channels, 0.0F) {}

    const AudioConfig& config() const noexcept { return config_; }
    std::size_t sample_count() const noexcept { return samples_.size(); }
    float* data() noexcept { return samples_.data(); }
    const float* data() const noexcept { return samples_.data(); }

    void clear() noexcept;
    float& sample(std::uint32_t frame, std::uint32_t channel) noexcept {
        return samples_[static_cast<std::size_t>(frame) * config_.channels + channel];
    }
    float sample(std::uint32_t frame, std::uint32_t channel) const noexcept {
        return samples_[static_cast<std::size_t>(frame) * config_.channels + channel];
    }
    double rms() const noexcept;

private:
    AudioConfig config_{};
    std::vector<float> samples_;
};

}  // namespace rabbitstudio
