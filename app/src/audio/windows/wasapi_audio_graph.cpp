#include "rabbitstudio/audio/audio_graph.hpp"

namespace rabbitstudio {

Result<void> validate_wasapi_audio_config(const AudioConfig& config) {
#if defined(_WIN32)
    if (config.sample_rate == 0 || config.channels == 0 || config.frames_per_block == 0) {
        return Error{ErrorCode::InvalidArgument, "WASAPI audio format must be positive"};
    }
    return {};
#else
    (void)config;
    return Error{ErrorCode::Unsupported, "WASAPI is only available on Windows"};
#endif
}

}  // namespace rabbitstudio
