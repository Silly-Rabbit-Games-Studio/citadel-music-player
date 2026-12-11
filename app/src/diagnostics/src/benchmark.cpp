#include "rabbitstudio/diagnostics/benchmark.hpp"

#include <algorithm>
#include <thread>
#include <vector>

namespace rabbitstudio {

BenchmarkScenario BenchmarkScenario::standard_1080p60() {
    return BenchmarkScenario{
        "standard-1080p60",
        1920,
        1080,
        60,
        2,
        true,
        true,
        400ull * 1024ull * 1024ull,
        5.0,
    };
}

BenchmarkReport evaluate_budget(const ResourceSnapshot& sample,
                                const BenchmarkScenario& scenario) noexcept {
    BenchmarkReport report{};
    report.memory_pass = sample.resident_bytes <= scenario.memory_budget_bytes;
    report.cpu_pass = sample.app_cpu_percent <= scenario.cpu_budget_percent;
    report.mean_cpu_percent = sample.app_cpu_percent;
    report.p95_cpu_percent = sample.app_cpu_percent;
    report.peak_resident_bytes = sample.resident_bytes;
    report.mean_resident_bytes = sample.resident_bytes;
    report.dropped_frames = sample.dropped_frames;
    return report;
}

BenchmarkReport BenchmarkRunner::run(const BenchmarkScenario& scenario,
                                     std::chrono::seconds duration) const {
    const auto sample_count = std::max<std::int64_t>(
        1, std::chrono::duration_cast<std::chrono::milliseconds>(duration).count() / 100);
    std::vector<ResourceSnapshot> samples;
    samples.reserve(static_cast<std::size_t>(sample_count));

    for (std::int64_t index = 0; index < sample_count; ++index) {
        samples.push_back(monitor_.sample());
        if (index + 1 < sample_count) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

    std::vector<double> cpu_values;
    cpu_values.reserve(samples.size());
    BenchmarkReport report{};
    for (const auto& sample : samples) {
        cpu_values.push_back(sample.app_cpu_percent);
        report.peak_resident_bytes = std::max(report.peak_resident_bytes, sample.resident_bytes);
        report.mean_resident_bytes += sample.resident_bytes / samples.size();
        report.dropped_frames += sample.dropped_frames;
    }

    std::sort(cpu_values.begin(), cpu_values.end());
    for (const double value : cpu_values) {
        report.mean_cpu_percent += value / static_cast<double>(cpu_values.size());
    }
    const auto p95_index = static_cast<std::size_t>(
        static_cast<double>(cpu_values.size() - 1) * 0.95);
    report.p95_cpu_percent = cpu_values[p95_index];
    report.cpu_pass = report.mean_cpu_percent <= scenario.cpu_budget_percent;
    report.memory_pass = report.peak_resident_bytes <= scenario.memory_budget_bytes;
    return report;
}

}  // namespace rabbitstudio
