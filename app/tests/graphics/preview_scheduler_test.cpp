#include <gtest/gtest.h>

#include "rabbitstudio/graphics/preview_scheduler.hpp"

namespace rabbitstudio {

TEST(PreviewSchedulerTest, MinimizedWindowUsesLongerRefreshInterval) {
    PreviewScheduler scheduler;
    const auto visible = scheduler.interval(WindowState::Visible, false, 0.0);
    const auto minimized = scheduler.interval(WindowState::Minimized, false, 0.0);

    EXPECT_GT(minimized, visible);
}

TEST(PreviewSchedulerTest, HighCpuUsesReducedRefreshInterval) {
    PreviewScheduler scheduler;
    const auto normal = scheduler.interval(WindowState::Visible, false, 2.0);
    const auto pressured = scheduler.interval(WindowState::Visible, false, 8.0);

    EXPECT_GT(pressured, normal);
}

TEST(PreviewSchedulerTest, SceneChangeKeepsPreviewResponsive) {
    PreviewScheduler scheduler;
    const auto changed = scheduler.interval(WindowState::Visible, true, 8.0);

    EXPECT_LE(changed, std::chrono::milliseconds(16));
}

}  // namespace rabbitstudio
