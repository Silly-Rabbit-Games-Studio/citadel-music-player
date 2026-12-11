#include "rabbitstudio/output/live_stream_session.hpp"

#include <chrono>
#include <limits>
#include <thread>

#include "rabbitstudio/audio/wasapi_capture.hpp"
#include "rabbitstudio/audio/live_audio_mixer.hpp"
#include "rabbitstudio/capture/windows_adapters.hpp"
#include "rabbitstudio/output/ffmpeg_aac_encoder.hpp"
#include "rabbitstudio/output/ffmpeg_h264_encoder.hpp"
#include "rabbitstudio/runtime/frame_pool.hpp"

namespace rabbitstudio {

struct WindowsLiveStreamSession::Impl {
    std::unique_ptr<FramePool> pool;
    std::unique_ptr<WindowsGraphicsCaptureSource> video_source;
    WindowsWasapiCapture audio_source;
    WindowsWasapiCapture microphone_source;
    std::unique_ptr<LiveAudioMixer> audio_mixer;
    FfmpegH264Encoder video_encoder;
    FfmpegAacEncoder audio_encoder;
    OutputEngine* output{nullptr};
    bool active{false};
    bool microphone_active{false};
};

namespace {

std::size_t live_frame_bytes(const EncoderConfig& config) {
    const auto pixels = static_cast<std::uint64_t>(config.width) * config.height;
    if (pixels == 0 || pixels > std::numeric_limits<std::size_t>::max() / 4u) return 0;
    return static_cast<std::size_t>(pixels * 4u);
}

Result<void> forward_packets(OutputEngine& output, const std::vector<LiveMediaPacket>& packets) {
    for (const auto& packet : packets) {
        auto result = output.push_stream_packet(packet);
        if (!result.has_value()) return result;
    }
    return {};
}

}  // namespace

WindowsLiveStreamSession::WindowsLiveStreamSession() : impl_(std::make_unique<Impl>()) {}

WindowsLiveStreamSession::~WindowsLiveStreamSession() = default;

Result<void> WindowsLiveStreamSession::start(const OutputConfig& config, OutputEngine& output) {
    if (impl_->active) return Error{ErrorCode::InvalidArgument, "A live stream session is already running"};
#if !defined(_WIN32)
    (void)config; (void)output;
    return Error{ErrorCode::Unsupported, "Native live capture is not yet available on this operating system"};
#else
    const auto bytes = live_frame_bytes(config.encoder);
    if (bytes == 0) return Error{ErrorCode::InvalidArgument, "Live video dimensions are invalid"};
    impl_->pool = std::make_unique<FramePool>(3, bytes);
    impl_->video_source = std::make_unique<WindowsGraphicsCaptureSource>(*impl_->pool);
    auto result = impl_->video_source->set_target(config.capture_target);
    if (!result.has_value()) return result;
    CaptureConfig capture;
    capture.width = config.encoder.width;
    capture.height = config.encoder.height;
    capture.frames_per_second = config.encoder.frames_per_second;
    capture.format = PixelFormat::Bgra8;
    result = impl_->video_source->start(capture);
    if (!result.has_value()) return result;
    result = config.desktop_audio_device_id.empty()
                 ? impl_->audio_source.open_default(AudioDeviceKind::Output)
                 : impl_->audio_source.open_device(AudioDeviceKind::Output, config.desktop_audio_device_id);
    if (!result.has_value()) { (void)impl_->video_source->stop(); return result; }
    auto format = impl_->audio_source.read_available();
    if (!format.has_value()) { (void)impl_->audio_source.close(); (void)impl_->video_source->stop(); return format.error(); }
    result = impl_->video_encoder.open(config.encoder);
    if (!result.has_value()) { (void)impl_->audio_source.close(); (void)impl_->video_source->stop(); return result; }
    result = impl_->audio_encoder.open(format.value().sample_rate, format.value().channels, 160000);
    if (!result.has_value()) { (void)impl_->audio_source.close(); (void)impl_->video_source->stop(); return result; }
    impl_->audio_mixer = std::make_unique<LiveAudioMixer>(format.value().sample_rate,
                                                          format.value().channels);
    result = impl_->audio_mixer->set_desktop_mix(config.desktop_audio_gain, config.desktop_audio_muted);
    if (!result.has_value()) { (void)impl_->audio_source.close(); (void)impl_->video_source->stop(); return result; }
    result = impl_->audio_mixer->set_microphone_mix(config.microphone_gain, config.microphone_muted);
    if (!result.has_value()) { (void)impl_->audio_source.close(); (void)impl_->video_source->stop(); return result; }
    impl_->microphone_active = (config.microphone_device_id.empty()
        ? impl_->microphone_source.open_default(AudioDeviceKind::Input)
        : impl_->microphone_source.open_device(AudioDeviceKind::Input, config.microphone_device_id)).has_value();
    auto prepared = config;
    auto video_config = impl_->video_encoder.codec_config();
    auto audio_config = impl_->audio_encoder.codec_config();
    if (!video_config.has_value() || !audio_config.has_value()) {
        (void)impl_->microphone_source.close(); (void)impl_->audio_source.close();
        (void)impl_->video_source->stop();
        return Error{ErrorCode::Internal, "Live encoders did not provide stream configuration"};
    }
    prepared.video = video_config.value();
    prepared.audio = audio_config.value();
    result = output.start_stream(prepared);
    if (!result.has_value()) {
        (void)impl_->microphone_source.close(); (void)impl_->audio_source.close();
        (void)impl_->video_source->stop(); return result;
    }
    impl_->output = &output;
    impl_->active = true;
    return {};
#endif
}

Result<void> WindowsLiveStreamSession::run(std::stop_token stop_token) {
    if (!impl_->active || impl_->output == nullptr)
        return Error{ErrorCode::Internal, "Live stream session is not started"};
    Result<void> final_result;
    while (!stop_token.stop_requested()) {
        bool handled_data = false;
        if (auto frame = impl_->video_source->acquire_frame(); frame.has_value()) {
            auto packets = impl_->video_encoder.encode_bgra(frame->lease.bytes(), frame->descriptor.timestamp_ns);
            if (!packets.has_value()) { final_result = packets.error(); break; }
            final_result = forward_packets(*impl_->output, packets.value());
            if (!final_result.has_value()) break;
            handled_data = true;
        }
        auto desktop = impl_->audio_source.read_available();
        if (!desktop.has_value()) { final_result = desktop.error(); break; }
        if (!desktop.value().samples.empty()) {
            final_result = impl_->audio_mixer->push_desktop(desktop.value());
            if (!final_result.has_value()) break;
        }
        if (impl_->microphone_active) {
            auto microphone = impl_->microphone_source.read_available();
            if (!microphone.has_value()) { final_result = microphone.error(); break; }
            if (!microphone.value().samples.empty()) {
                final_result = impl_->audio_mixer->push_microphone(microphone.value());
                if (!final_result.has_value()) break;
            }
        }
        if (auto mixed = impl_->audio_mixer->take_available(); mixed.has_value()) {
            auto packets = impl_->audio_encoder.encode(mixed->samples, mixed->timestamp_ns);
            if (!packets.has_value()) { final_result = packets.error(); break; }
            final_result = forward_packets(*impl_->output, packets.value());
            if (!final_result.has_value()) break;
            handled_data = true;
        }
        if (!handled_data) std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    auto video_flush = impl_->video_encoder.flush();
    if (video_flush.has_value() && final_result.has_value())
        final_result = forward_packets(*impl_->output, video_flush.value());
    auto audio_flush = impl_->audio_encoder.flush();
    if (audio_flush.has_value() && final_result.has_value())
        final_result = forward_packets(*impl_->output, audio_flush.value());
    const auto output_result = impl_->output->stop_stream();
    (void)impl_->microphone_source.close();
    (void)impl_->audio_source.close();
    (void)impl_->video_source->stop();
    impl_->active = false;
    impl_->microphone_active = false;
    impl_->audio_mixer.reset();
    impl_->output = nullptr;
    if (!final_result.has_value()) return final_result;
    return output_result;
}

}  // namespace rabbitstudio
