#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string_view>

#include "rabbitstudio/output/windows_display_recording.hpp"

namespace {

struct Arguments {
    std::filesystem::path output_path;
    std::uint32_t width{1920};
    std::uint32_t height{1080};
    std::uint32_t duration_ms{5000};
};

bool parse_uint32(std::string_view text, std::uint32_t& value) {
    std::uint32_t parsed = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (error != std::errc{} || end != text.data() + text.size() || parsed == 0) {
        return false;
    }
    value = parsed;
    return true;
}

void print_usage() {
    std::cout << "Usage: rabbitstudio_record_primary_display --output <file.mp4> [--duration-ms <n>] "
                 "[--width <n>] [--height <n>]\n";
}

bool parse_arguments(int argc, char** argv, Arguments& arguments, bool& help_requested) {
    for (int index = 1; index < argc; ++index) {
        const std::string_view option(argv[index]);
        if (option == "--help") {
            print_usage();
            help_requested = true;
            return false;
        }
        if (index + 1 >= argc) {
            std::cerr << "Missing value for " << option << "\n";
            return false;
        }

        const std::string_view value(argv[++index]);
        if (option == "--output") {
            arguments.output_path = std::filesystem::path(value);
        } else if (option == "--duration-ms") {
            if (!parse_uint32(value, arguments.duration_ms)) {
                std::cerr << "Invalid duration: " << value << "\n";
                return false;
            }
        } else if (option == "--width") {
            if (!parse_uint32(value, arguments.width)) {
                std::cerr << "Invalid width: " << value << "\n";
                return false;
            }
        } else if (option == "--height") {
            if (!parse_uint32(value, arguments.height)) {
                std::cerr << "Invalid height: " << value << "\n";
                return false;
            }
        } else {
            std::cerr << "Unknown option: " << option << "\n";
            return false;
        }
    }

    if (arguments.output_path.empty()) {
        std::cerr << "An --output <file.mp4> path is required\n";
        return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Arguments arguments;
    bool help_requested = false;
    if (!parse_arguments(argc, argv, arguments, help_requested)) {
        if (help_requested) {
            return 0;
        }
        print_usage();
        return 2;
    }

    rabbitstudio::WindowsDisplayRecordingConfig config;
    config.capture = rabbitstudio::CaptureConfig::test_1080p60(arguments.width, arguments.height);
    config.encoder = rabbitstudio::EncoderConfig::test_h264_1080p60();
    config.encoder.width = arguments.width;
    config.encoder.height = arguments.height;
    config.output_path = arguments.output_path;
    config.duration = std::chrono::milliseconds{arguments.duration_ms};

    rabbitstudio::WindowsDisplayRecordingSession session;
    const auto result = session.run(config);
    if (!result.has_value()) {
        std::cerr << "FAIL display recording: " << result.error().message << "\n";
        return 1;
    }

    std::error_code error;
    const auto absolute_path = std::filesystem::absolute(config.output_path, error);
    std::cout << "PASS display recording: frames=" << result.value() << " output="
              << (error ? config.output_path : absolute_path) << "\n";
    return 0;
}
