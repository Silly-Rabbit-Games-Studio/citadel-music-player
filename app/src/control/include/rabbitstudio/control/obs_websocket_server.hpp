#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

struct ObsRequestResult {
    bool success{false};
    std::uint32_t code{402};
    std::string comment;
    std::string response_data_json{"{}"};
};

using ObsRequestHandler = std::function<ObsRequestResult(std::string_view request_type)>;

class LocalObsWebSocketServer final {
public:
    explicit LocalObsWebSocketServer(ObsRequestHandler handler = {});
    ~LocalObsWebSocketServer();

    LocalObsWebSocketServer(const LocalObsWebSocketServer&) = delete;
    LocalObsWebSocketServer& operator=(const LocalObsWebSocketServer&) = delete;

    Result<void> start(std::uint16_t port = 4455);
    Result<void> stop();
    bool running() const noexcept;
    std::uint16_t port() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
