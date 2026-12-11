#include <gtest/gtest.h>

#include "rabbitstudio/diagnostics/benchmark.hpp"

namespace rabbitstudio {

TEST(BenchmarkTest, StandardScenarioPassesWhenValuesMeetBudget) {
    const BenchmarkReport report = evaluate_budget(
        ResourceSnapshot{250ull * 1024ull * 1024ull, 3.2, 2.0, 0u, 0u, 4.0, 1u},
        BenchmarkScenario::standard_1080p60());

    EXPECT_TRUE(report.memory_pass);
    EXPECT_TRUE(report.cpu_pass);
}

TEST(BenchmarkTest, StandardScenarioFailsWhenMemoryExceedsBudget) {
    const BenchmarkReport report = evaluate_budget(
        ResourceSnapshot{401ull * 1024ull * 1024ull, 3.2, 2.0, 0u, 0u, 4.0, 1u},
        BenchmarkScenario::standard_1080p60());

    EXPECT_FALSE(report.memory_pass);
    EXPECT_TRUE(report.cpu_pass);
}

TEST(BenchmarkTest, StandardScenarioFailsWhenCpuExceedsBudget) {
    const BenchmarkReport report = evaluate_budget(
        ResourceSnapshot{250ull * 1024ull * 1024ull, 5.1, 2.0, 0u, 0u, 4.0, 1u},
        BenchmarkScenario::standard_1080p60());

    EXPECT_TRUE(report.memory_pass);
    EXPECT_FALSE(report.cpu_pass);
}

}  // namespace rabbitstudio
