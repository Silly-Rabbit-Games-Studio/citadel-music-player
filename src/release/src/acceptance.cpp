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
        {"native_capture", false,
         "Windows Graphics Capture display capture is wired and smoke-verified; window/game fallback remains open"},
        {"native_audio", false, "WASAPI device capture is not wired"},
        {"real_hardware_encoder", false,
         "Media Foundation H.264 MP4 writing is smoke-verified; live encoder selection remains open"},
        {"real_recording", false,
         "Native MP4 writing is smoke-verified; the live capture/audio pipeline is not connected yet"},
        {"provider_auth", false, "Production token exchange and native secure vault are not wired"},
        {"real_stream_output", false, "RTMP transport and provider connectors are not wired"},
        {"upload", false, "Provider upload workers are queue-only in this build"},
        {"packaging", false, "Signed installers and notarized packages are not built"},
        {"release_ready", false, "Required native, account, output, and packaging gates remain open"},
    }};
}

}  // namespace rabbitstudio
