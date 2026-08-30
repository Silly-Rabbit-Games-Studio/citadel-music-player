#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

using RecordingPath = std::filesystem::path;

class ReplayBuffer {
public:
    ReplayBuffer(std::size_t max_packets, std::size_t max_bytes);

    void push(EncodedPacket packet);
    Result<RecordingPath> save_last(std::chrono::seconds duration) const;
    Result<RecordingPath> save_last(std::chrono::seconds duration, const RecordingPath& path) const;

    std::size_t packet_count() const noexcept { return size_; }
    std::size_t buffered_bytes() const noexcept { return buffered_bytes_; }
    std::uint64_t oldest_timestamp_ns() const noexcept;

private:
    const EncodedPacket& at(std::size_t logical_index) const noexcept;

    std::size_t max_bytes_{0};
    std::vector<EncodedPacket> packets_;
    std::size_t start_{0};
    std::size_t size_{0};
    std::size_t buffered_bytes_{0};
};

}  // namespace rabbitstudio
