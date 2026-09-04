#pragma once

#include <memory>
#include <stop_token>

#include "rabbitstudio/output/output_engine.hpp"

namespace rabbitstudio {

class ILiveStreamSession {
public:
    virtual ~ILiveStreamSession() = default;
    virtual Result<void> start(const OutputConfig& config, OutputEngine& output) = 0;
    virtual Result<void> run(std::stop_token stop_token) = 0;
};

class WindowsLiveStreamSession final : public ILiveStreamSession {
public:
    WindowsLiveStreamSession();
    ~WindowsLiveStreamSession() override;
    WindowsLiveStreamSession(const WindowsLiveStreamSession&) = delete;
    WindowsLiveStreamSession& operator=(const WindowsLiveStreamSession&) = delete;

    Result<void> start(const OutputConfig& config, OutputEngine& output) override;
    Result<void> run(std::stop_token stop_token) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
