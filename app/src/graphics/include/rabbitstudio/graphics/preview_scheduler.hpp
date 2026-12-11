#pragma once

#include <chrono>

namespace rabbitstudio {

enum class WindowState { Visible, Minimized };

class PreviewScheduler {
public:
    std::chrono::milliseconds interval(WindowState window_state,
                                       bool scene_changed,
                                       double app_cpu_percent) const noexcept;
};

}  // namespace rabbitstudio
