#include "rabbitstudio/output/ffmpeg_aac_encoder.hpp"

#include <algorithm>
#include <string>

#if defined(RABBITSTUDIO_HAS_FFMPEG)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
}
#endif

namespace rabbitstudio {
namespace {

#if defined(RABBITSTUDIO_HAS_FFMPEG)
std::string codec_error(int code) {
    char message[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(code, message, sizeof(message));
    return message;
}
#endif

}  // namespace

struct FfmpegAacEncoder::Impl {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    AVCodecContext* context{nullptr};
#endif
    std::vector<float> pending;
    std::uint32_t sample_rate{0};
    std::uint16_t channels{0};
    std::uint64_t first_timestamp_ns{0};
    std::uint64_t emitted_frames{0};
    bool has_timestamp{false};
};

FfmpegAacEncoder::FfmpegAacEncoder() : impl_(std::make_unique<Impl>()) {}

FfmpegAacEncoder::~FfmpegAacEncoder() {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    avcodec_free_context(&impl_->context);
#endif
}

Result<void> FfmpegAacEncoder::open(std::uint32_t sample_rate,
                                    std::uint16_t channels,
                                    std::uint32_t bitrate_bps) {
    if (sample_rate == 0 || channels == 0 || channels > 8 || bitrate_bps == 0) {
        return Error{ErrorCode::InvalidArgument, "AAC sample rate, channels, and bitrate must be valid"};
    }
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Unsupported, "FFmpeg AAC encoding is unavailable"};
#else
    avcodec_free_context(&impl_->context);
    const auto* codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (codec == nullptr) return Error{ErrorCode::Unsupported, "No AAC encoder is installed"};
    impl_->context = avcodec_alloc_context3(codec);
    if (impl_->context == nullptr) return Error{ErrorCode::Internal, "Unable to allocate the AAC encoder"};
    impl_->context->sample_rate = static_cast<int>(sample_rate);
    impl_->context->sample_fmt = AV_SAMPLE_FMT_FLTP;
    impl_->context->bit_rate = bitrate_bps;
    impl_->context->time_base = AVRational{1, static_cast<int>(sample_rate)};
    av_channel_layout_default(&impl_->context->ch_layout, channels);
    const auto result = avcodec_open2(impl_->context, codec, nullptr);
    if (result < 0) {
        avcodec_free_context(&impl_->context);
        return Error{ErrorCode::Unsupported, "Unable to open the AAC encoder: " + codec_error(result)};
    }
    impl_->pending.clear();
    impl_->sample_rate = sample_rate;
    impl_->channels = channels;
    impl_->emitted_frames = 0;
    impl_->has_timestamp = false;
    return {};
#endif
}

Result<AacCodecConfig> FfmpegAacEncoder::codec_config() const {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Unsupported, "FFmpeg AAC encoding is unavailable"};
#else
    if (impl_->context == nullptr) {
        return Error{ErrorCode::Internal, "AAC encoder is not open"};
    }
    AacCodecConfig config;
    config.sample_rate = impl_->sample_rate;
    config.channels = impl_->channels;
    config.bitrate_bps = static_cast<std::uint32_t>(impl_->context->bit_rate);
    if (impl_->context->extradata != nullptr && impl_->context->extradata_size > 0) {
        config.extradata.resize(static_cast<std::size_t>(impl_->context->extradata_size));
        std::copy_n(reinterpret_cast<const std::byte*>(impl_->context->extradata),
                    impl_->context->extradata_size, config.extradata.begin());
    }
    return config;
#endif
}

Result<std::vector<LiveMediaPacket>> FfmpegAacEncoder::encode(
    std::span<const float> interleaved_samples,
    std::uint64_t timestamp_ns) {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    (void)interleaved_samples;
    (void)timestamp_ns;
    return Error{ErrorCode::Unsupported, "FFmpeg AAC encoding is unavailable"};
#else
    if (impl_->context == nullptr) return Error{ErrorCode::Internal, "AAC encoder is not open"};
    if (interleaved_samples.size() % impl_->channels != 0) {
        return Error{ErrorCode::InvalidArgument, "Audio samples do not contain complete channel frames"};
    }
    if (!impl_->has_timestamp) {
        impl_->first_timestamp_ns = timestamp_ns;
        impl_->has_timestamp = true;
    }
    impl_->pending.insert(impl_->pending.end(), interleaved_samples.begin(), interleaved_samples.end());
    std::vector<LiveMediaPacket> output;
    const auto frame_samples = static_cast<std::size_t>(impl_->context->frame_size);
    const auto required = frame_samples * impl_->channels;
    while (impl_->pending.size() >= required) {
        AVFrame* frame = av_frame_alloc();
        if (frame == nullptr) return Error{ErrorCode::Internal, "Unable to allocate an AAC frame"};
        frame->format = impl_->context->sample_fmt;
        frame->sample_rate = impl_->context->sample_rate;
        frame->nb_samples = impl_->context->frame_size;
        av_channel_layout_copy(&frame->ch_layout, &impl_->context->ch_layout);
        auto result = av_frame_get_buffer(frame, 0);
        if (result >= 0) {
            for (std::uint16_t channel = 0; channel < impl_->channels; ++channel) {
                auto* destination = reinterpret_cast<float*>(frame->data[channel]);
                for (std::size_t sample = 0; sample < frame_samples; ++sample)
                    destination[sample] = impl_->pending[sample * impl_->channels + channel];
            }
            frame->pts = static_cast<std::int64_t>(impl_->emitted_frames * frame_samples);
            result = avcodec_send_frame(impl_->context, frame);
        }
        av_frame_free(&frame);
        if (result < 0) return Error{ErrorCode::Internal, "AAC frame encoding failed: " + codec_error(result)};
        impl_->pending.erase(impl_->pending.begin(), impl_->pending.begin() + static_cast<std::ptrdiff_t>(required));

        AVPacket* packet = av_packet_alloc();
        if (packet == nullptr) return Error{ErrorCode::Internal, "Unable to allocate an AAC packet"};
        while ((result = avcodec_receive_packet(impl_->context, packet)) >= 0) {
            const auto timestamp = impl_->first_timestamp_ns +
                (impl_->emitted_frames * frame_samples * 1000000000ull) / impl_->sample_rate;
            LiveMediaPacket live{MediaKind::Audio, MediaCodec::Aac, timestamp, false, {}};
            live.payload.resize(static_cast<std::size_t>(packet->size));
            std::copy_n(reinterpret_cast<const std::byte*>(packet->data), packet->size, live.payload.begin());
            output.push_back(std::move(live));
            ++impl_->emitted_frames;
            av_packet_unref(packet);
        }
        av_packet_free(&packet);
        if (result != AVERROR(EAGAIN) && result != AVERROR_EOF)
            return Error{ErrorCode::Internal, "AAC packet retrieval failed: " + codec_error(result)};
    }
    return output;
#endif
}

Result<std::vector<LiveMediaPacket>> FfmpegAacEncoder::flush() {
#if !defined(RABBITSTUDIO_HAS_FFMPEG)
    return Error{ErrorCode::Unsupported, "FFmpeg AAC encoding is unavailable"};
#else
    if (impl_->context == nullptr) return Error{ErrorCode::Internal, "AAC encoder is not open"};
    auto result = avcodec_send_frame(impl_->context, nullptr);
    if (result < 0) return Error{ErrorCode::Internal, "AAC flush failed: " + codec_error(result)};
    std::vector<LiveMediaPacket> output;
    AVPacket* packet = av_packet_alloc();
    if (packet == nullptr) return Error{ErrorCode::Internal, "Unable to allocate an AAC packet"};
    while ((result = avcodec_receive_packet(impl_->context, packet)) >= 0) {
        const auto frame_samples = static_cast<std::uint64_t>(impl_->context->frame_size);
        const auto timestamp = impl_->first_timestamp_ns +
            (impl_->emitted_frames * frame_samples * 1000000000ull) / impl_->sample_rate;
        LiveMediaPacket live{MediaKind::Audio, MediaCodec::Aac, timestamp, false, {}};
        live.payload.resize(static_cast<std::size_t>(packet->size));
        std::copy_n(reinterpret_cast<const std::byte*>(packet->data), packet->size, live.payload.begin());
        output.push_back(std::move(live));
        ++impl_->emitted_frames;
        av_packet_unref(packet);
    }
    av_packet_free(&packet);
    if (result != AVERROR_EOF && result != AVERROR(EAGAIN))
        return Error{ErrorCode::Internal, "AAC flush retrieval failed: " + codec_error(result)};
    return output;
#endif
}

}  // namespace rabbitstudio
