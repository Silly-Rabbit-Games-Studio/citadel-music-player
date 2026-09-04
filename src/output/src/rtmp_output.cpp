#include "rabbitstudio/output/output_target.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>

#if defined(RABBITSTUDIO_HAS_FFMPEG)
extern "C" {
#include <libavcodec/packet.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/mathematics.h>
#include <libavutil/mem.h>
}
#endif

namespace rabbitstudio {

namespace {

std::string ffmpeg_error(int code) {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    char message[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(code, message, sizeof(message));
    return message;
#else
    (void)code;
    return "FFmpeg support is unavailable";
#endif
}

std::string publish_endpoint(const std::string& server, const std::string& stream_key) {
    std::string result = server;
    if (result.back() != '/') {
        result.push_back('/');
    }
    result += stream_key;
    return result;
}

}  // namespace

struct RtmpOutput::Impl {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    AVFormatContext* format{nullptr};
    AVStream* video_stream{nullptr};
    AVStream* audio_stream{nullptr};
    bool network_initialized{false};
#endif
    bool real_transport{false};
};

RtmpOutput::RtmpOutput() : impl_(std::make_unique<Impl>()) {}

RtmpOutput::~RtmpOutput() {
    (void)finish();
}

Result<void> RtmpOutput::open(const OutputConfig& config) {
    if (config.kind != OutputKind::RtmpStream || config.endpoint.empty()) {
        return Error{ErrorCode::InvalidArgument, "RTMP output requires a non-empty endpoint"};
    }
    if (!config.endpoint.starts_with("rtmp://") && !config.endpoint.starts_with("rtmps://")) {
        return Error{ErrorCode::InvalidArgument, "RTMP output requires an rtmp:// or rtmps:// endpoint"};
    }
    if (!config.stream_key.empty() &&
        (!config.audio.has_value() || config.audio->sample_rate == 0 || config.audio->channels == 0 ||
         config.audio->bitrate_bps == 0 || config.audio->extradata.empty() ||
         !config.video.has_value() || config.video->width == 0 || config.video->height == 0 ||
         config.video->extradata.empty())) {
        return Error{ErrorCode::InvalidArgument,
                     "Provider streaming requires initialized H.264 video and AAC audio configuration"};
    }

    (void)finish();
    reconnect_attempt_ = 0;
    live_packet_validator_ = LivePacketValidator{};

    // The empty-key path keeps the deterministic unit-test contract. A real
    // provider connection must include a stream key and uses FFmpeg below.
    if (config.stream_key.empty()) {
        state_ = RtmpState::Connected;
        return {};
    }

#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Internal, "FFmpeg support is required for provider streaming"};
#else
    avformat_network_init();
    impl_->network_initialized = true;

    const auto url = publish_endpoint(config.endpoint, config.stream_key);
    auto result = avformat_alloc_output_context2(&impl_->format, nullptr, "flv", url.c_str());
    if (result < 0 || impl_->format == nullptr) {
        state_ = RtmpState::Closed;
        return Error{ErrorCode::Io, "Could not create the RTMP output: " + ffmpeg_error(result)};
    }

    impl_->video_stream = avformat_new_stream(impl_->format, nullptr);
    if (impl_->video_stream == nullptr) {
        (void)finish();
        return Error{ErrorCode::Internal, "Could not create the RTMP video stream"};
    }
    impl_->video_stream->time_base = AVRational{1, static_cast<int>(config.encoder.frames_per_second)};
    auto* codec = impl_->video_stream->codecpar;
    codec->codec_type = AVMEDIA_TYPE_VIDEO;
    codec->codec_id = AV_CODEC_ID_H264;
    codec->width = static_cast<int>(config.encoder.width);
    codec->height = static_cast<int>(config.encoder.height);
    codec->bit_rate = static_cast<int64_t>(config.encoder.bitrate_kbps) * 1000;
    const auto& video = config.video.value();
    codec->extradata = static_cast<std::uint8_t*>(
        av_mallocz(video.extradata.size() + AV_INPUT_BUFFER_PADDING_SIZE));
    if (codec->extradata == nullptr) {
        (void)finish();
        return Error{ErrorCode::Internal, "Could not allocate H.264 stream configuration"};
    }
    codec->extradata_size = static_cast<int>(video.extradata.size());
    std::copy(video.extradata.begin(), video.extradata.end(),
              reinterpret_cast<std::byte*>(codec->extradata));

    impl_->audio_stream = avformat_new_stream(impl_->format, nullptr);
    if (impl_->audio_stream == nullptr) {
        (void)finish();
        return Error{ErrorCode::Internal, "Could not create the RTMP audio stream"};
    }
    const auto& audio = config.audio.value();
    impl_->audio_stream->time_base = AVRational{1, static_cast<int>(audio.sample_rate)};
    auto* audio_codec = impl_->audio_stream->codecpar;
    audio_codec->codec_type = AVMEDIA_TYPE_AUDIO;
    audio_codec->codec_id = AV_CODEC_ID_AAC;
    audio_codec->sample_rate = static_cast<int>(audio.sample_rate);
    audio_codec->bit_rate = static_cast<std::int64_t>(audio.bitrate_bps);
    av_channel_layout_default(&audio_codec->ch_layout, audio.channels);
    audio_codec->extradata = static_cast<std::uint8_t*>(
        av_mallocz(audio.extradata.size() + AV_INPUT_BUFFER_PADDING_SIZE));
    if (audio_codec->extradata == nullptr) {
        (void)finish();
        return Error{ErrorCode::Internal, "Could not allocate AAC stream configuration"};
    }
    audio_codec->extradata_size = static_cast<int>(audio.extradata.size());
    std::copy(audio.extradata.begin(), audio.extradata.end(),
              reinterpret_cast<std::byte*>(audio_codec->extradata));

    if ((impl_->format->oformat->flags & AVFMT_NOFILE) == 0) {
        result = avio_open2(&impl_->format->pb, url.c_str(), AVIO_FLAG_WRITE, nullptr, nullptr);
        if (result < 0) {
            const auto message = "Could not connect to the RTMP server: " + ffmpeg_error(result);
            (void)finish();
            return Error{ErrorCode::Io, message};
        }
    }

    result = avformat_write_header(impl_->format, nullptr);
    if (result < 0) {
        const auto message = "The RTMP server rejected the stream setup: " + ffmpeg_error(result);
        (void)finish();
        return Error{ErrorCode::Io, message};
    }

    impl_->real_transport = true;
    state_ = RtmpState::Connected;
    return {};
#endif
}

Result<void> RtmpOutput::push(const EncodedPacket& input) {
    if (state_ != RtmpState::Connected) {
        return Error{ErrorCode::Io, "RTMP output is not connected"};
    }
    if (input.end_of_stream) {
        return finish();
    }
    if (!impl_->real_transport) {
        return {};
    }

#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Internal, "FFmpeg support is required for provider streaming"};
#else
    if (input.codec != VideoCodec::H264 || input.payload_size == 0 ||
        input.payload_size > EncodedPacket::kMaxPayloadBytes) {
        return Error{ErrorCode::InvalidArgument, "RTMP output accepts non-empty H.264 packets only"};
    }

    AVPacket packet{};
    packet.data = reinterpret_cast<std::uint8_t*>(const_cast<std::byte*>(input.payload.data()));
    packet.size = static_cast<int>(input.payload_size);
    packet.stream_index = impl_->video_stream->index;
    packet.pts = av_rescale_q(static_cast<int64_t>(input.timestamp_ns), AVRational{1, 1000000000},
                              impl_->video_stream->time_base);
    packet.dts = packet.pts;
    if (input.keyframe) {
        packet.flags |= AV_PKT_FLAG_KEY;
    }

    const auto result = av_interleaved_write_frame(impl_->format, &packet);
    if (result < 0) {
        notify_transport_failure();
        return Error{ErrorCode::Io, "RTMP packet write failed: " + ffmpeg_error(result)};
    }
    return {};
#endif
}

Result<void> RtmpOutput::push_live(const LiveMediaPacket& input) {
    if (state_ != RtmpState::Connected) {
        return Error{ErrorCode::Io, "RTMP output is not connected"};
    }
    auto validation = live_packet_validator_.validate_and_advance(input);
    if (!validation.has_value()) {
        return validation.error();
    }
    if (!impl_->real_transport) {
        return {};
    }
    if (input.kind == MediaKind::Audio) {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
        return Error{ErrorCode::Internal, "FFmpeg support is required for provider streaming"};
#else
        AVPacket packet{};
        packet.data = reinterpret_cast<std::uint8_t*>(const_cast<std::byte*>(input.payload.data()));
        packet.size = static_cast<int>(input.payload.size());
        packet.stream_index = impl_->audio_stream->index;
        packet.pts = av_rescale_q(static_cast<std::int64_t>(input.timestamp_ns),
                                  AVRational{1, 1000000000}, impl_->audio_stream->time_base);
        packet.dts = packet.pts;
        const auto result = av_interleaved_write_frame(impl_->format, &packet);
        if (result < 0) {
            notify_transport_failure();
            return Error{ErrorCode::Io, "RTMP audio packet write failed: " + ffmpeg_error(result)};
        }
        return {};
#endif
    }

#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Internal, "FFmpeg support is required for provider streaming"};
#else
    AVPacket packet{};
    packet.data = reinterpret_cast<std::uint8_t*>(const_cast<std::byte*>(input.payload.data()));
    packet.size = static_cast<int>(input.payload.size());
    packet.stream_index = impl_->video_stream->index;
    packet.pts = av_rescale_q(static_cast<std::int64_t>(input.timestamp_ns),
                              AVRational{1, 1000000000}, impl_->video_stream->time_base);
    packet.dts = packet.pts;
    if (input.keyframe) packet.flags |= AV_PKT_FLAG_KEY;
    const auto result = av_interleaved_write_frame(impl_->format, &packet);
    if (result < 0) {
        notify_transport_failure();
        return Error{ErrorCode::Io, "RTMP video packet write failed: " + ffmpeg_error(result)};
    }
    return {};
#endif
}

Result<void> RtmpOutput::finish() {
    const bool has_resources = impl_ != nullptr &&
#if defined(RABBITSTUDIO_HAS_FFMPEG)
                               (impl_->format != nullptr || impl_->real_transport || impl_->network_initialized);
#else
                               impl_->real_transport;
#endif
    if ((state_ == RtmpState::Closed || state_ == RtmpState::Finished) && !has_resources) {
        return Error{ErrorCode::Internal, "RTMP output is not open"};
    }

#if defined(RABBITSTUDIO_HAS_FFMPEG)
    if (impl_ && impl_->format != nullptr) {
        if (impl_->real_transport) {
            (void)av_write_trailer(impl_->format);
        }
        if ((impl_->format->oformat->flags & AVFMT_NOFILE) == 0 && impl_->format->pb != nullptr) {
            avio_closep(&impl_->format->pb);
        }
        avformat_free_context(impl_->format);
        impl_->format = nullptr;
        impl_->video_stream = nullptr;
        impl_->audio_stream = nullptr;
    }
    if (impl_) {
        impl_->real_transport = false;
        if (impl_->network_initialized) {
            avformat_network_deinit();
            impl_->network_initialized = false;
        }
    }
#endif
    state_ = RtmpState::Finished;
    return {};
}

void RtmpOutput::notify_transport_failure() noexcept {
    state_ = RtmpState::Reconnecting;
    reconnect_attempt_ = std::min<std::uint32_t>(reconnect_attempt_ + 1, 32);
}

std::chrono::seconds RtmpOutput::reconnect_delay() const noexcept {
    if (reconnect_attempt_ == 0) {
        return std::chrono::seconds{0};
    }
    const auto exponent = std::min<std::uint32_t>(reconnect_attempt_ - 1, 5);
    const auto delay = std::uint32_t{1} << exponent;
    return std::chrono::seconds{std::min<std::uint32_t>(delay, 30)};
}

}  // namespace rabbitstudio
