#pragma once

#include <chrono>
#include <cstdint>
#include <string>

#include "rabbitstudio/diagnostics/resource_monitor.hpp"

namespace rabbitstudio {

struct BenchmarkScenario {
    std::string name;
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::uint32_t frames_per_second{0};
    std::uint32_t active_video_sources{0};
    bool preview_enabled{false};
    bool hardware_encoding{false};
    std::uint64_t memory_budget_bytes{0};
    double cpu_budget_percent{0.0};

    static BenchmarkScenario standard_1080p60();
};

struct BenchmarkReport {
    bool memory_pass{false};
    bool cpu_pass{false};
    double mean_cpu_percent{0.0};
    double p95_cpu_percent{0.0};
    std::uint64_t peak_resident_bytes{0};
    std::uint64_t mean_resident_bytes{0};
    std::uint64_t dropped_frames{0};
};

BenchmarkReport evaluate_budget(const ResourceSnapshot& sample,
                                const BenchmarkScenario& scenario) noexcept;

class BenchmarkRunner {
public:
    explicit BenchmarkRunner(ResourceMonitor& monitor) noexcept : monitor_(monitor) {}

    BenchmarkReport run(const BenchmarkScenario& scenario,
                        std::chrono::seconds duration) const;

private:
    ResourceMonitor& monitor_;
};

}  // namespace rabbitstudio
