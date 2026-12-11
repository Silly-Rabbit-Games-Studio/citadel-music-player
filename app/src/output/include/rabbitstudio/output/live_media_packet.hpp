#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

enum class MediaKind { Video, Audio };
enum class MediaCodec { H264, Aac };

struct LiveMediaPacket {
    MediaKind kind{MediaKind::Video};
    MediaCodec codec{MediaCodec::H264};
    std::uint64_t timestamp_ns{0};
    bool keyframe{false};
    std::vector<std::byte> payload;
};

class LivePacketValidator final {
public:
    static constexpr std::size_t kMaxPayloadBytes = 4u * 1024u * 1024u;

    Result<void> validate_and_advance(const LiveMediaPacket& packet);

private:
    std::uint64_t last_video_timestamp_{0};
    std::uint64_t last_audio_timestamp_{0};
    bool has_video_{false};
    bool has_audio_{false};
};

}  // namespace rabbitstudio
