#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

#include "rabbitstudio/control/obs_websocket_protocol.hpp"
#include "rabbitstudio/control/obs_websocket_server.hpp"
#include "rabbitstudio/output/windows_display_recording.hpp"

namespace {

struct Arguments {
    std::filesystem::path output_path;
    std::uint32_t width{1920};
    std::uint32_t height{1080};
    std::uint32_t duration_ms{5000};
    std::uint16_t control_port{4455};
    bool control_server{false};
};

class RecordingWorker final {
public:
    explicit RecordingWorker(rabbitstudio::WindowsDisplayRecordingConfig config)
        : config_(std::move(config)) {}

    ~RecordingWorker() { stop(); }

    rabbitstudio::ObsRequestResult handle(std::string_view request_type) {
        if (request_type == "GetVersion") {
            return {true, 100, {},
                    R"({"obsWebSocketVersion":"5.0.0","rpcVersion":1,"platform":"Stilly Rabbit Studios Music Player","platformDescription":"Native C++ local recorder"})"};
        }
        if (request_type == "GetRecordStatus") {
            const auto output = rabbitstudio::obs_websocket::json_escape(config_.output_path.generic_string());
            return {true, 100, {},
                    std::string{"{\"outputActive\":"} + (active_.load(std::memory_order_acquire) ? "true" : "false") +
                        ",\"outputPath\":\"" + output + "\"}"};
        }
        if (request_type == "StartRecord") {
            return start();
        }
        if (request_type == "StopRecord") {
            return stop_recording();
        }
        if (request_type == "StartStream" || request_type == "StopStream") {
            return {false, 501, "Streaming output is not wired in this build", "{}"};
        }
        return {false, 204, "Request type is not supported by Rabbit Studio", "{}"};
    }

    void stop() noexcept {
        if (worker_.joinable()) {
            worker_.request_stop();
            worker_.join();
        }
        active_.store(false, std::memory_order_release);
    }

private:
    rabbitstudio::ObsRequestResult start() {
        if (active_.exchange(true, std::memory_order_acq_rel)) {
            return {false, 402, "Recording is already active", "{}"};
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        {
            std::scoped_lock lock(mutex_);
            last_error_.clear();
            frames_written_ = 0;
        }
        worker_ = std::jthread([this](std::stop_token stop_token) {
            rabbitstudio::WindowsDisplayRecordingSession session;
            const auto result = session.run(config_, stop_token);
            {
                std::scoped_lock lock(mutex_);
                if (result.has_value()) {
                    frames_written_ = result.value();
                } else {
                    last_error_ = result.error().message;
                }
            }
            active_.store(false, std::memory_order_release);
        });
        return {true, 100, {}, "{}"};
    }

    rabbitstudio::ObsRequestResult stop_recording() {
        if (!active_.load(std::memory_order_acquire) && !worker_.joinable()) {
            return {false, 402, "Recording is not active", "{}"};
        }
        stop();
        std::scoped_lock lock(mutex_);
        if (!last_error_.empty()) {
            return {false, 500, last_error_, "{}"};
        }
        return {true, 100, {}, std::string{"{\"framesWritten\":"} + std::to_string(frames_written_) + "}"};
    }

    rabbitstudio::WindowsDisplayRecordingConfig config_;
    std::jthread worker_;
    std::atomic<bool> active_{false};
    std::mutex mutex_;
    std::uint64_t frames_written_{0};
    std::string last_error_;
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
                 "[--width <n>] [--height <n>] [--control-server] [--control-port <n>]\n";
}

bool parse_arguments(int argc, char** argv, Arguments& arguments, bool& help_requested) {
    for (int index = 1; index < argc; ++index) {
        const std::string_view option(argv[index]);
        if (option == "--help") {
            print_usage();
            help_requested = true;
            return false;
        }
        if (option == "--control-server") {
            arguments.control_server = true;
            continue;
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
        } else if (option == "--control-port") {
            std::uint32_t port = 0;
            if (!parse_uint32(value, port) || port > 65535u) {
                std::cerr << "Invalid control port: " << value << "\n";
                return false;
            }
            arguments.control_port = static_cast<std::uint16_t>(port);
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

    if (arguments.control_server) {
        config.duration = std::chrono::hours{24};
        RecordingWorker worker(config);
        rabbitstudio::LocalObsWebSocketServer server([&worker](std::string_view request_type) {
            return worker.handle(request_type);
        });
        const auto start_result = server.start(arguments.control_port);
        if (!start_result.has_value()) {
            std::cerr << "FAIL control server: " << start_result.error().message << "\n";
            return 1;
        }
        std::cout << "PASS control server: ws://127.0.0.1:" << server.port()
                  << " output=" << config.output_path << "\n";
        while (server.running()) {
            std::this_thread::sleep_for(std::chrono::milliseconds{100});
        }
        worker.stop();
        return 0;
    }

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
