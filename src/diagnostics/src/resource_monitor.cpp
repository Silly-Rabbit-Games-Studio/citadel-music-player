#include "rabbitstudio/diagnostics/resource_monitor.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace rabbitstudio {
namespace {

std::uint64_t monotonic_now_ns() noexcept {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

#if defined(_WIN32)
std::uint64_t file_time_100ns(const FILETIME& time) noexcept {
    ULARGE_INTEGER value{};
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return value.QuadPart;
}

std::uint64_t resident_bytes() noexcept {
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) == 0) {
        return 0;
    }
    return static_cast<std::uint64_t>(counters.WorkingSetSize);
}

std::uint64_t process_time_100ns() noexcept {
    FILETIME creation{};
    FILETIME exit{};
    FILETIME kernel{};
    FILETIME user{};
    if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user) == 0) {
        return 0;
    }
    return file_time_100ns(kernel) + file_time_100ns(user);
}
#else
std::uint64_t resident_bytes() noexcept { return 0; }
std::uint64_t process_time_100ns() noexcept { return 0; }
#endif

}  // namespace

ResourceSnapshot ResourceMonitor::sample() const noexcept {
    const std::uint64_t now_ns = monotonic_now_ns();
    const std::uint64_t process_now_100ns = process_time_100ns();

    double cpu_percent = 0.0;
    if (has_previous_sample_ && now_ns > previous_wall_time_ns_ &&
        process_now_100ns >= previous_process_time_100ns_) {
        const auto wall_delta_ns = now_ns - previous_wall_time_ns_;
        const auto process_delta_ns = (process_now_100ns - previous_process_time_100ns_) * 100ull;
        const auto processor_count = std::max(1u, std::thread::hardware_concurrency());
        cpu_percent = static_cast<double>(process_delta_ns) * 100.0 /
                      static_cast<double>(wall_delta_ns) /
                      static_cast<double>(processor_count);
        cpu_percent = std::clamp(cpu_percent, 0.0, 100.0);
    }

    previous_wall_time_ns_ = now_ns;
    previous_process_time_100ns_ = process_now_100ns;
    has_previous_sample_ = true;

    return ResourceSnapshot{
        resident_bytes(),
        cpu_percent,
        0.0,
        0,
        0,
        0.0,
        now_ns,
    };
}

}  // namespace rabbitstudio
