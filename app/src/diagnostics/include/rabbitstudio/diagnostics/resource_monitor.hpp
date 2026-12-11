#pragma once

#include <cstdint>

namespace rabbitstudio {

struct ResourceSnapshot {
    std::uint64_t resident_bytes{0};
    double app_cpu_percent{0.0};
    double gpu_ms{0.0};
    std::uint64_t queue_depth{0};
    std::uint64_t dropped_frames{0};
    double encoder_latency_ms{0.0};
    std::uint64_t timestamp_ns{0};
};

class ResourceMonitor {
public:
    ResourceMonitor() noexcept = default;

    ResourceSnapshot sample() const noexcept;

private:
    mutable std::uint64_t previous_process_time_100ns_{0};
    mutable std::uint64_t previous_wall_time_ns_{0};
    mutable bool has_previous_sample_{false};
};

}  // namespace rabbitstudio
