#include "rabbitstudio/output/replay_buffer.hpp"

#include <chrono>
#include <limits>
#include <string>

#include "rabbitstudio/output/muxer.hpp"

namespace rabbitstudio {

ReplayBuffer::ReplayBuffer(std::size_t max_packets, std::size_t max_bytes)
    : max_bytes_(max_bytes), packets_(max_packets) {}

void ReplayBuffer::push(EncodedPacket packet) {
    if (packets_.empty() || packet.payload_size > EncodedPacket::kMaxPayloadBytes || packet.payload_size > max_bytes_) {
        return;
    }

    while (size_ > 0 && (size_ == packets_.size() || buffered_bytes_ + packet.payload_size > max_bytes_)) {
        buffered_bytes_ -= at(0).payload_size;
        start_ = (start_ + 1) % packets_.size();
        --size_;
    }

    const auto index = (start_ + size_) % packets_.size();
    packets_[index] = packet;
    ++size_;
    buffered_bytes_ += packet.payload_size;
}

const EncodedPacket& ReplayBuffer::at(std::size_t logical_index) const noexcept {
    return packets_[(start_ + logical_index) % packets_.size()];
}

std::uint64_t ReplayBuffer::oldest_timestamp_ns() const noexcept {
    return size_ == 0 ? 0 : at(0).timestamp_ns;
}

Result<RecordingPath> ReplayBuffer::save_last(std::chrono::seconds duration) const {
    if (size_ == 0) {
        return Error{ErrorCode::NotFound, "Replay buffer is empty"};
    }
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() /
                      ("rabbitstudio-replay-" + std::to_string(stamp) + ".mkv");
    return save_last(duration, path);
}

Result<RecordingPath> ReplayBuffer::save_last(std::chrono::seconds duration, const RecordingPath& path) const {
    if (duration.count() < 0) {
        return Error{ErrorCode::InvalidArgument, "Replay duration must not be negative"};
    }
    if (size_ == 0) {
        return Error{ErrorCode::NotFound, "Replay buffer is empty"};
    }

    const auto newest = at(size_ - 1).timestamp_ns;
    const auto duration_ns = static_cast<std::uint64_t>(duration.count()) * 1000000000ull;
    const auto cutoff = newest > duration_ns ? newest - duration_ns : 0;

    MkvMuxer muxer;
    auto open_result = muxer.open(path);
    if (!open_result.has_value()) {
        return open_result.error();
    }
    for (std::size_t index = 0; index < size_; ++index) {
        const auto& packet = at(index);
        if (packet.timestamp_ns >= cutoff) {
            auto push_result = muxer.push(packet);
            if (!push_result.has_value()) {
                return push_result.error();
            }
        }
    }
    auto finish_result = muxer.finish();
    if (!finish_result.has_value()) {
        return finish_result.error();
    }
    return path;
}

}  // namespace rabbitstudio
