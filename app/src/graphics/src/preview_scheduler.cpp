#include "rabbitstudio/graphics/preview_scheduler.hpp"

namespace rabbitstudio {

std::chrono::milliseconds PreviewScheduler::interval(WindowState window_state,
                                                     bool scene_changed,
                                                     double app_cpu_percent) const noexcept {
    if (scene_changed) {
        return std::chrono::milliseconds(16);
    }
    if (window_state == WindowState::Minimized) {
        return std::chrono::milliseconds(1000);
    }
    if (app_cpu_percent > 5.0) {
        return std::chrono::milliseconds(33);
    }
    return std::chrono::milliseconds(16);
}

}  // namespace rabbitstudio
