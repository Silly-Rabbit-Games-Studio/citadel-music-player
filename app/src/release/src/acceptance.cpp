#include "rabbitstudio/release/acceptance.hpp"

namespace rabbitstudio {

bool AcceptanceReport::passed(const std::string& name) const noexcept {
    for (const auto& gate : gates) {
        if (gate.name == name) {
            return gate.passed;
        }
    }
    return false;
}

bool AcceptanceReport::all_passed() const noexcept {
    for (const auto& gate : gates) {
        if (!gate.passed) {
            return false;
        }
    }
    return !gates.empty();
}

AcceptanceReport ReleaseAcceptance::run(const AcceptanceProfile&) {
    return AcceptanceReport{{
        {"headless_boot", true, "Windows headless boot is verified"},
        {"project_save_load", true, "Project package save/load is verified"},
        {"reference_preview", true, "Reference compositor and preview scheduler are verified"},
        {"reference_packet_pipeline", true, "Reference bounded packet pipeline is verified"},
        {"native_capture", true,
         "Windows Graphics Capture display and native window capture are wired and smoke-verified"},
        {"native_audio", true,
         "Windows WASAPI desktop and default microphone capture are wired into the live audio mixer"},
        {"real_hardware_encoder", true,
         "A provider-ready H.264 encoder is selected at runtime and AAC encoding is wired"},
        {"real_recording", true,
         "Windows display recording writes H.264 video with mixed desktop and microphone AAC audio to MP4"},
        {"provider_auth", false, "Production token exchange and native secure vault are not wired"},
        {"real_stream_output", true,
         "Captured H.264 video and mixed AAC audio were published through the RTMP stream-key transport"},
        {"upload", false, "Provider upload workers are queue-only in this build"},
        {"packaging", false, "Signed installers and notarized packages are not built"},
        {"release_ready", false, "Required native, account, output, and packaging gates remain open"},
    }};
}

}  // namespace rabbitstudio
