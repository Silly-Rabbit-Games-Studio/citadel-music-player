#include "rabbitstudio/output/ffmpeg_h264_encoder.hpp"

#include <algorithm>
#include <string>

#if defined(RABBITSTUDIO_HAS_FFMPEG)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}
#endif

namespace rabbitstudio {
namespace {

#if defined(RABBITSTUDIO_HAS_FFMPEG)
std::string video_error(int code) {
    char message[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(code, message, sizeof(message));
    return message;
}

const AVCodec* find_cpu_h264_encoder() {
    void* iterator = nullptr;
    const AVCodec* codec = nullptr;
    while ((codec = av_codec_iterate(&iterator)) != nullptr) {
        if (!av_codec_is_encoder(codec) || codec->id != AV_CODEC_ID_H264) {
            continue;
        }
        const enum AVPixelFormat* formats = nullptr;
        int format_count = 0;
        if (avcodec_get_supported_config(nullptr, codec, AV_CODEC_CONFIG_PIX_FORMAT, 0,
                                         reinterpret_cast<const void**>(&formats), &format_count) < 0) {
            continue;
        }
        for (int index = 0; index < format_count; ++index) {
            if (formats[index] == AV_PIX_FMT_YUV420P) {
                return codec;
            }
        }
    }
    return nullptr;
}
#endif

}  // namespace

struct FfmpegH264Encoder::Impl {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    AVCodecContext* context{nullptr};
    SwsContext* scaler{nullptr};
    AVFrame* frame{nullptr};
#endif
    EncoderConfig config{};
    std::uint64_t first_timestamp_ns{0};
    std::int64_t submitted_frames{0};
    bool has_timestamp{false};
};

FfmpegH264Encoder::FfmpegH264Encoder() : impl_(std::make_unique<Impl>()) {}

FfmpegH264Encoder::~FfmpegH264Encoder() {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    av_frame_free(&impl_->frame);
    sws_freeContext(impl_->scaler);
    avcodec_free_context(&impl_->context);
#endif
}

Result<void> FfmpegH264Encoder::open(const EncoderConfig& config) {
    if (config.codec != VideoCodec::H264 || config.width == 0 || config.height == 0 ||
        config.frames_per_second == 0 || config.bitrate_kbps == 0 ||
        (config.width % 2u) != 0 || (config.height % 2u) != 0) {
        return Error{ErrorCode::InvalidArgument, "H.264 requires positive, even dimensions, frame rate, and bitrate"};
    }
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Unsupported, "FFmpeg H.264 encoding is unavailable"};
#else
    av_frame_free(&impl_->frame);
    sws_freeContext(impl_->scaler);
    impl_->scaler = nullptr;
    avcodec_free_context(&impl_->context);

    const auto* codec = find_cpu_h264_encoder();
    if (codec == nullptr) return Error{ErrorCode::Unsupported, "No CPU-compatible H.264 encoder is installed"};
    impl_->context = avcodec_alloc_context3(codec);
    if (impl_->context == nullptr) return Error{ErrorCode::Internal, "Unable to allocate H.264 encoder"};
    impl_->context->width = static_cast<int>(config.width);
    impl_->context->height = static_cast<int>(config.height);
    impl_->context->pix_fmt = AV_PIX_FMT_YUV420P;
    impl_->context->time_base = AVRational{1, static_cast<int>(config.frames_per_second)};
    impl_->context->framerate = AVRational{static_cast<int>(config.frames_per_second), 1};
    impl_->context->bit_rate = static_cast<std::int64_t>(config.bitrate_kbps) * 1000;
    impl_->context->gop_size = static_cast<int>(config.frames_per_second * 2u);
    impl_->context->max_b_frames = 0;
    impl_->context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    av_opt_set(impl_->context->priv_data, "preset", "veryfast", 0);
    av_opt_set(impl_->context->priv_data, "tune", "zerolatency", 0);
    auto result = avcodec_open2(impl_->context, codec, nullptr);
    if (result < 0) return Error{ErrorCode::Unsupported, "Unable to open H.264 encoder: " + video_error(result)};

    impl_->frame = av_frame_alloc();
    if (impl_->frame == nullptr) return Error{ErrorCode::Internal, "Unable to allocate H.264 frame"};
    impl_->frame->format = impl_->context->pix_fmt;
    impl_->frame->width = impl_->context->width;
    impl_->frame->height = impl_->context->height;
    result = av_frame_get_buffer(impl_->frame, 32);
    if (result < 0) return Error{ErrorCode::Internal, "Unable to allocate H.264 frame pixels"};
    impl_->scaler = sws_getContext(impl_->context->width, impl_->context->height, AV_PIX_FMT_BGRA,
                                   impl_->context->width, impl_->context->height, AV_PIX_FMT_YUV420P,
                                   SWS_FAST_BILINEAR, nullptr, nullptr, nullptr);
    if (impl_->scaler == nullptr) return Error{ErrorCode::Internal, "Unable to create H.264 color converter"};
    impl_->config = config;
    impl_->submitted_frames = 0;
    impl_->has_timestamp = false;
    return {};
#endif
}

Result<H264CodecConfig> FfmpegH264Encoder::codec_config() const {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Unsupported, "FFmpeg H.264 encoding is unavailable"};
#else
    if (impl_->context == nullptr) return Error{ErrorCode::Internal, "H.264 encoder is not open"};
    H264CodecConfig config{impl_->config.width, impl_->config.height,
                           impl_->config.frames_per_second, impl_->config.bitrate_kbps, {}};
    if (impl_->context->extradata != nullptr && impl_->context->extradata_size > 0) {
        config.extradata.resize(static_cast<std::size_t>(impl_->context->extradata_size));
        std::copy_n(reinterpret_cast<const std::byte*>(impl_->context->extradata),
                    impl_->context->extradata_size, config.extradata.begin());
    }
    return config;
#endif
}

Result<std::vector<LiveMediaPacket>> FfmpegH264Encoder::encode_bgra(
    std::span<const std::byte> bgra, std::uint64_t timestamp_ns) {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    (void)bgra; (void)timestamp_ns;
    return Error{ErrorCode::Unsupported, "FFmpeg H.264 encoding is unavailable"};
#else
    if (impl_->context == nullptr || impl_->frame == nullptr || impl_->scaler == nullptr)
        return Error{ErrorCode::Internal, "H.264 encoder is not open"};
    const auto required = static_cast<std::size_t>(impl_->config.width) * impl_->config.height * 4u;
    if (bgra.size() != required) return Error{ErrorCode::InvalidArgument, "BGRA frame size does not match encoder dimensions"};
    if (!impl_->has_timestamp) { impl_->first_timestamp_ns = timestamp_ns; impl_->has_timestamp = true; }
    auto result = av_frame_make_writable(impl_->frame);
    if (result < 0) return Error{ErrorCode::Internal, "H.264 frame is not writable"};
    const std::uint8_t* source[] = {reinterpret_cast<const std::uint8_t*>(bgra.data())};
    const int source_stride[] = {static_cast<int>(impl_->config.width * 4u)};
    sws_scale(impl_->scaler, source, source_stride, 0, impl_->context->height,
              impl_->frame->data, impl_->frame->linesize);
    impl_->frame->pts = impl_->submitted_frames++;
    result = avcodec_send_frame(impl_->context, impl_->frame);
    if (result < 0) return Error{ErrorCode::Internal, "H.264 frame encoding failed: " + video_error(result)};

    std::vector<LiveMediaPacket> output;
    AVPacket* packet = av_packet_alloc();
    if (packet == nullptr) return Error{ErrorCode::Internal, "Unable to allocate H.264 packet"};
    while ((result = avcodec_receive_packet(impl_->context, packet)) >= 0) {
        const auto pts = packet->pts < 0 ? 0 : static_cast<std::uint64_t>(packet->pts);
        LiveMediaPacket live{MediaKind::Video, MediaCodec::H264,
            impl_->first_timestamp_ns + pts * 1000000000ull / impl_->config.frames_per_second,
            (packet->flags & AV_PKT_FLAG_KEY) != 0, {}};
        live.payload.resize(static_cast<std::size_t>(packet->size));
        std::copy_n(reinterpret_cast<const std::byte*>(packet->data), packet->size, live.payload.begin());
        output.push_back(std::move(live));
        av_packet_unref(packet);
    }
    av_packet_free(&packet);
    if (result != AVERROR(EAGAIN) && result != AVERROR_EOF)
        return Error{ErrorCode::Internal, "H.264 packet retrieval failed: " + video_error(result)};
    return output;
#endif
}

Result<std::vector<LiveMediaPacket>> FfmpegH264Encoder::flush() {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Unsupported, "FFmpeg H.264 encoding is unavailable"};
#else
    if (impl_->context == nullptr) return Error{ErrorCode::Internal, "H.264 encoder is not open"};
    auto result = avcodec_send_frame(impl_->context, nullptr);
    if (result < 0) return Error{ErrorCode::Internal, "H.264 flush failed: " + video_error(result)};
    std::vector<LiveMediaPacket> output;
    AVPacket* packet = av_packet_alloc();
    if (packet == nullptr) return Error{ErrorCode::Internal, "Unable to allocate H.264 packet"};
    while ((result = avcodec_receive_packet(impl_->context, packet)) >= 0) {
        const auto pts = packet->pts < 0 ? 0 : static_cast<std::uint64_t>(packet->pts);
        LiveMediaPacket live{MediaKind::Video, MediaCodec::H264,
            impl_->first_timestamp_ns + pts * 1000000000ull / impl_->config.frames_per_second,
            (packet->flags & AV_PKT_FLAG_KEY) != 0, {}};
        live.payload.resize(static_cast<std::size_t>(packet->size));
        std::copy_n(reinterpret_cast<const std::byte*>(packet->data), packet->size, live.payload.begin());
        output.push_back(std::move(live));
        av_packet_unref(packet);
    }
    av_packet_free(&packet);
    if (result != AVERROR_EOF && result != AVERROR(EAGAIN))
        return Error{ErrorCode::Internal, "H.264 flush retrieval failed: " + video_error(result)};
    return output;
#endif
}

}  // namespace rabbitstudio
