#include <gtest/gtest.h>

#include "rabbitstudio/diagnostics/resource_monitor.hpp"

namespace rabbitstudio {

TEST(ResourceMonitorTest, SampleContainsResidentMemoryAndTimestamp) {
    ResourceMonitor monitor;
    const ResourceSnapshot sample = monitor.sample();

    EXPECT_GT(sample.resident_bytes, 0u);
    EXPECT_GT(sample.timestamp_ns, 0u);
}

TEST(ResourceMonitorTest, FirstSampleDoesNotReportSpuriousCpuUsage) {
    ResourceMonitor monitor;
    const ResourceSnapshot sample = monitor.sample();

    EXPECT_GE(sample.app_cpu_percent, 0.0);
    EXPECT_LE(sample.app_cpu_percent, 100.0);
}

}  // namespace rabbitstudio
