#pragma once

#include <string>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

enum class HostPlatform { Windows, MacOS, Linux };
enum class AudioDeviceKind { Input, Output };

struct HostMediaProfile {
    HostPlatform platform{HostPlatform::Windows};
    std::string screen_backend;
    std::string audio_backend;
};

struct AudioDeviceInfo {
    std::string id;
    std::string name;
    AudioDeviceKind kind{AudioDeviceKind::Input};
    bool is_default{false};
};

HostMediaProfile detect_host_media_profile();
Result<std::vector<AudioDeviceInfo>> discover_native_audio_devices();

}  // namespace rabbitstudio
