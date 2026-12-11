#include "rabbitstudio/capture/capture_source.hpp"

#include <algorithm>
#include <limits>

namespace rabbitstudio {

Result<void> SyntheticVideoSource::start(const CaptureConfig& config) {
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0) {
        status_ = {SourceStatusKind::Stopped, "Capture dimensions and frame rate must be positive"};
        return Error{ErrorCode::InvalidArgument, status_.message};
    }

    const auto pixel_count = static_cast<std::uint64_t>(config.width) * config.height;
    const auto required_bytes = pixel_count * 4ull;
    if (required_bytes > pool_.bytes_per_slot()) {
        status_ = {SourceStatusKind::Stopped, "Frame pool slot is smaller than capture frame"};
        return Error{ErrorCode::InvalidArgument, status_.message};
    }

    config_ = config;
    next_timestamp_ns_ = 0;
    status_ = {SourceStatusKind::Running, "Synthetic source running"};
    return {};
}

Result<void> SyntheticVideoSource::stop() {
    status_ = {SourceStatusKind::Stopped, "Synthetic source stopped"};
    return {};
}

std::optional<CapturedFrame> SyntheticVideoSource::acquire_frame() {
    if (status_.kind != SourceStatusKind::Running && status_.kind != SourceStatusKind::Degraded) {
        return std::nullopt;
    }

    FrameLease lease = pool_.acquire();
    if (!lease.valid()) {
        status_ = {SourceStatusKind::Degraded, "Frame pool exhausted"};
        return std::nullopt;
    }

    const auto pixel_count = static_cast<std::uint64_t>(config_.width) * config_.height;
    const auto required_bytes = static_cast<std::size_t>(pixel_count * 4ull);
    if (lease.bytes().size() < required_bytes) {
        status_ = {SourceStatusKind::Degraded, "Frame lease is smaller than capture frame"};
        return std::nullopt;
    }

    const auto pattern = static_cast<unsigned char>((next_timestamp_ns_ / 1000000ull) & 0xffull);
    std::fill_n(lease.bytes().begin(), required_bytes, std::byte{pattern});
    const FrameDescriptor descriptor{
        config_.width,
        config_.height,
        config_.format,
        next_timestamp_ns_,
    };
    next_timestamp_ns_ += 1000000000ull / config_.frames_per_second;
    status_ = {SourceStatusKind::Running, "Synthetic source running"};
    return CapturedFrame{descriptor, std::move(lease)};
}

}  // namespace rabbitstudio
