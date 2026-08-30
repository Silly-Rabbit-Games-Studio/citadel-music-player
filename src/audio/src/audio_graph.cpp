#include "rabbitstudio/audio/audio_graph.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rabbitstudio {
namespace {

bool valid_config(const AudioConfig& config) noexcept {
    return config.sample_rate > 0 && config.channels > 0 && config.frames_per_block > 0 &&
           static_cast<std::uint64_t>(config.channels) * config.frames_per_block <= AudioGraph::kMaxSourceSamples;
}

float clipped(float value) noexcept {
    return std::clamp(value, -1.0F, 1.0F);
}

}  // namespace

AudioGraph::AudioGraph(AudioConfig master_config) noexcept
    : master_config_(master_config), sources_(std::make_unique<SourceState[]>(kMaxSources)) {}

void AudioBlock::clear() noexcept {
    std::fill(samples_.begin(), samples_.end(), 0.0F);
}

double AudioBlock::rms() const noexcept {
    if (samples_.empty()) {
        return 0.0;
    }

    double sum = 0.0;
    for (const float sample_value : samples_) {
        sum += static_cast<double>(sample_value) * sample_value;
    }
    return std::sqrt(sum / static_cast<double>(samples_.size()));
}

AudioGraph::SourceState* AudioGraph::find(AudioSourceId id) noexcept {
    for (std::size_t index = 0; index < kMaxSources; ++index) {
        auto& source = sources_[index];
        if (source.active && source.id == id) {
            return &source;
        }
    }
    return nullptr;
}

const AudioGraph::SourceState* AudioGraph::find(AudioSourceId id) const noexcept {
    for (std::size_t index = 0; index < kMaxSources; ++index) {
        const auto& source = sources_[index];
        if (source.active && source.id == id) {
            return &source;
        }
    }
    return nullptr;
}

Result<void> AudioGraph::add_source(AudioSourceId id, AudioConfig config) {
    if (id == AudioSourceId{} || !valid_config(config)) {
        return Error{ErrorCode::InvalidArgument, "Audio source id and format must be valid"};
    }
    if (config.sample_rate != master_config_.sample_rate || config.channels != master_config_.channels ||
        config.frames_per_block != master_config_.frames_per_block) {
        return Error{ErrorCode::Unsupported, "Audio source format must match the master graph format"};
    }
    if (find(id) != nullptr) {
        return Error{ErrorCode::InvalidArgument, "Audio source id is already registered"};
    }

    for (std::size_t index = 0; index < kMaxSources; ++index) {
        auto& source = sources_[index];
        if (!source.active) {
            source = SourceState{};
            source.active = true;
            source.id = id;
            source.config = config;
            source.sample_count = static_cast<std::size_t>(config.channels) * config.frames_per_block;
            return {};
        }
    }
    return Error{ErrorCode::Internal, "Audio source capacity is exhausted"};
}

Result<void> AudioGraph::set_gain(AudioSourceId id, float gain) {
    if (!std::isfinite(gain) || gain < 0.0F || gain > 4.0F) {
        return Error{ErrorCode::InvalidArgument, "Audio gain must be finite and between 0 and 4"};
    }
    auto* source = find(id);
    if (source == nullptr) {
        return Error{ErrorCode::NotFound, "Audio source was not found"};
    }
    source->gain = gain;
    return {};
}

Result<void> AudioGraph::set_mute(AudioSourceId id, bool muted) {
    auto* source = find(id);
    if (source == nullptr) {
        return Error{ErrorCode::NotFound, "Audio source was not found"};
    }
    source->muted = muted;
    return {};
}

Result<void> AudioGraph::set_sync_offset(AudioSourceId id, std::chrono::milliseconds offset) {
    auto* source = find(id);
    if (source == nullptr) {
        return Error{ErrorCode::NotFound, "Audio source was not found"};
    }
    source->sync_offset = offset;
    return {};
}

Result<void> AudioGraph::set_source_constant(AudioSourceId id, float value) {
    if (!std::isfinite(value)) {
        return Error{ErrorCode::InvalidArgument, "Audio source value must be finite"};
    }
    auto* source = find(id);
    if (source == nullptr) {
        return Error{ErrorCode::NotFound, "Audio source was not found"};
    }
    std::fill_n(source->samples.begin(), source->sample_count, value);
    return {};
}

Result<void> AudioGraph::set_source_block(AudioSourceId id, std::span<const float> interleaved_samples) {
    auto* source = find(id);
    if (source == nullptr) {
        return Error{ErrorCode::NotFound, "Audio source was not found"};
    }
    if (interleaved_samples.size() != source->sample_count) {
        return Error{ErrorCode::InvalidArgument, "Audio source block does not match the graph format"};
    }
    std::copy(interleaved_samples.begin(), interleaved_samples.end(), source->samples.begin());
    return {};
}

Result<void> AudioGraph::render_block(AudioTimestamp timestamp, AudioBlock& output) const {
    if (output.config() != master_config_ || !valid_config(master_config_)) {
        return Error{ErrorCode::InvalidArgument, "Audio output block does not match the graph format"};
    }

    output.clear();
    const auto timestamp_us = timestamp.count();
    for (std::size_t index = 0; index < kMaxSources; ++index) {
        const auto& source = sources_[index];
        if (!source.active || source.muted || source.sample_count == 0) {
            continue;
        }

        const auto offset_us = source.sync_offset.count() * 1000;
        if (timestamp_us < offset_us) {
            continue;
        }
        const auto source_timestamp_us = timestamp_us - offset_us;
        const auto source_frame = static_cast<std::size_t>(
            (source_timestamp_us * static_cast<std::int64_t>(source.config.sample_rate)) / 1000000) %
            source.config.frames_per_block;

        for (std::uint32_t frame = 0; frame < master_config_.frames_per_block; ++frame) {
            const auto source_frame_index = (source_frame + frame) % source.config.frames_per_block;
            for (std::uint32_t channel = 0; channel < master_config_.channels; ++channel) {
                const auto source_index = source_frame_index * source.config.channels + channel;
                const auto mixed = output.sample(frame, channel) + source.samples[source_index] * source.gain;
                output.sample(frame, channel) = clipped(mixed);
            }
        }
    }
    return {};
}

}  // namespace rabbitstudio
