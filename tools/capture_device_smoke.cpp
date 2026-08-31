#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <thread>

#include "rabbitstudio/capture/windows_adapters.hpp"

int main(int argc, char** argv) {
    bool display_requested = false;
    for (int index = 1; index < argc; ++index) {
        if (std::string_view(argv[index]) == "--display") {
            display_requested = true;
        }
    }
    if (!display_requested) {
        std::cout << "SKIP display: pass --display to request a Windows display capture check\n";
        return 0;
    }

    constexpr std::uint32_t width = 1920;
    constexpr std::uint32_t height = 1080;
    rabbitstudio::FramePool pool(4, static_cast<std::size_t>(width) * height * 4u);
    rabbitstudio::WindowsGraphicsCaptureSource source(pool);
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
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
    }

    std::cout << "FAIL display: " << source.status().message << "\n";
    (void)source.stop();
    return 1;
}
