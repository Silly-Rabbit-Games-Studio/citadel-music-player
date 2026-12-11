#include "rabbitstudio/output/encoder.hpp"

#if defined(RABBITSTUDIO_HAS_FFMPEG)
extern "C" {
#include <libavcodec/avcodec.h>
}
#endif

namespace rabbitstudio {

Result<void> validate_media_foundation_encoder_config(const EncoderConfig& config) {
#if defined(_WIN32)
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0 || config.bitrate_kbps == 0) {
        return Error{ErrorCode::InvalidArgument, "Media Foundation encoder format must be positive"};
    }
    return Error{ErrorCode::Unsupported,
                 "The native Media Foundation encoder adapter is not wired into the reference backend yet"};
#else
    (void)config;
    return Error{ErrorCode::Unsupported, "Media Foundation is only available on Windows"};
#endif
}

Result<LiveEncoderSupport> detect_ffmpeg_live_encoder_support() {
#if defined(RABBITSTUDIO_HAS_FFMPEG)
    return LiveEncoderSupport{avcodec_find_encoder(AV_CODEC_ID_H264) != nullptr,
                              avcodec_find_encoder(AV_CODEC_ID_AAC) != nullptr};
#else
    return Error{ErrorCode::Unsupported, "FFmpeg live encoders are unavailable"};
#endif
}

}  // namespace rabbitstudio
