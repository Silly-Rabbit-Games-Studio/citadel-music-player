#include <chrono>
#include <iostream>
#include <stop_token>
#include <thread>

#include "rabbitstudio/output/live_stream_session.hpp"
#include "rabbitstudio/output/output_engine.hpp"
#include "rabbitstudio/output/output_target.hpp"

int main() {
#if !defined(_WIN32)
    std::cerr << "Native live-stream smoke is currently available on Windows only\n";
    return 2;
#else
    rabbitstudio::RtmpOutput target;
    rabbitstudio::OutputEngine output(target);
    rabbitstudio::WindowsLiveStreamSession session;
    rabbitstudio::OutputConfig config;
    config.kind = rabbitstudio::OutputKind::RtmpStream;
    config.encoder = rabbitstudio::EncoderConfig::test_h264_1080p60();
    config.encoder.width = 1280;
    config.encoder.height = 720;
    config.encoder.frames_per_second = 30;
    config.encoder.bitrate_kbps = 2500;
    config.endpoint = "rtmp://127.0.0.1:1935/live";
    config.stream_key = "rabbit-native-smoke";

    auto result = session.start(config, output);
    if (!result.has_value()) {
        std::cerr << "FAIL native stream start: " << result.error().message << '\n';
        return 1;
    }

    std::stop_source stop;
    std::jthread timer([&stop] {
        std::this_thread::sleep_for(std::chrono::seconds{5});
        stop.request_stop();
    });
    result = session.run(stop.get_token());
    if (!result.has_value()) {
        std::cerr << "FAIL native stream run: " << result.error().message << '\n';
        return 1;
    }
    std::cout << "PASS native display and audio RTMP stream\n";
    return 0;
#endif
}
