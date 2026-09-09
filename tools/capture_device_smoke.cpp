#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <thread>

#include "rabbitstudio/capture/windows_adapters.hpp"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif

int main(int argc, char** argv) {
    bool display_requested = false;
    bool self_window_requested = false;
    for (int index = 1; index < argc; ++index) {
        if (std::string_view(argv[index]) == "--display") {
            display_requested = true;
        } else if (std::string_view(argv[index]) == "--window-self") {
            self_window_requested = true;
        }
    }
    if (!display_requested && !self_window_requested) {
        std::cout << "SKIP capture: pass --display or --window-self to request a Windows capture check\n";
        return 0;
    }

    const std::uint32_t width = self_window_requested ? 640u : 1920u;
    const std::uint32_t height = self_window_requested ? 360u : 1080u;
    rabbitstudio::FramePool pool(4, static_cast<std::size_t>(width) * height * 4u);
    rabbitstudio::WindowsGraphicsCaptureSource source(pool);
#if defined(_WIN32)
    HWND test_window = nullptr;
    if (self_window_requested) {
        test_window = CreateWindowExW(0, L"STATIC", L"Stilly Rabbit Studios Music Player Native Window Capture Smoke",
                                      WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100,
                                      static_cast<int>(width), static_cast<int>(height),
                                      nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (test_window == nullptr) {
            std::cout << "FAIL window: could not create the native test window\n";
            return 1;
        }
        UpdateWindow(test_window);
        const auto target = source.set_target({rabbitstudio::CaptureTargetKind::Window,
                                               reinterpret_cast<std::uintptr_t>(test_window)});
        if (!target.has_value()) {
            std::cout << "FAIL window: " << target.error().message << "\n";
            DestroyWindow(test_window);
            return 1;
        }
    }
#endif
    const auto start = source.start(rabbitstudio::CaptureConfig::test_1080p60(width, height));
    if (!start.has_value()) {
        std::cout << "FAIL display: " << source.status().message << "\n";
        return 1;
    }

    for (int attempt = 0; attempt < 40; ++attempt) {
        if (const auto frame = source.acquire_frame(); frame.has_value()) {
            std::cout << "PASS display: " << frame->descriptor.width << 'x'
                      << frame->descriptor.height << " timestamp="
                      << frame->descriptor.timestamp_ns << " bytes="
                      << frame->lease.bytes().size() << "\n";
            (void)source.stop();
#if defined(_WIN32)
            if (test_window != nullptr) DestroyWindow(test_window);
#endif
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
    }

    std::cout << "FAIL display: " << source.status().message << "\n";
    (void)source.stop();
#if defined(_WIN32)
    if (test_window != nullptr) DestroyWindow(test_window);
#endif
    return 1;
}
