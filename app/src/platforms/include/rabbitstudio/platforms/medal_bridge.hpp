#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

struct HttpHeader {
    std::string name;
    std::string value;
};

struct MedalClipRequest {
    std::string public_key;
    std::string event_id;
    std::string event_name;
    std::uint32_t duration_seconds{30};
    std::uint32_t capture_delay_ms{0};
};

struct MedalLocalApiRequest {
    std::string url;
    std::vector<HttpHeader> headers;
    std::string body;
};

class MedalLocalApiTransport {
public:
    virtual ~MedalLocalApiTransport() = default;
    virtual Result<void> post(std::string_view url,
                              const std::vector<HttpHeader>& headers,
                              std::string_view body) = 0;
};

class MedalLocalApiClient final : public MedalLocalApiTransport {
public:
    explicit MedalLocalApiClient(std::chrono::milliseconds timeout = std::chrono::seconds{2});

    Result<void> post(std::string_view url,
                      const std::vector<HttpHeader>& headers,
                      std::string_view body) override;

private:
    std::chrono::milliseconds timeout_;
};

class MedalBridge final {
public:
    static std::string sign_in_url();

    static Result<MedalLocalApiRequest> build_clip_request(const MedalClipRequest& request);

    static Result<void> trigger_clip(const MedalClipRequest& request, MedalLocalApiTransport& transport);

    static Result<std::filesystem::path> export_recording(const std::filesystem::path& source,
                                                           const std::filesystem::path& medal_folder,
                                                           std::string_view title);
};

}  // namespace rabbitstudio
