#pragma once

#include <memory>
#include <optional>

#include "rabbitstudio/capture/capture_source.hpp"

namespace rabbitstudio {

class WindowsGraphicsCaptureSource final : public ICaptureSource {
public:
    struct Impl;

    explicit WindowsGraphicsCaptureSource(FramePool& pool) noexcept;
    ~WindowsGraphicsCaptureSource() override;

    WindowsGraphicsCaptureSource(const WindowsGraphicsCaptureSource&) = delete;
    WindowsGraphicsCaptureSource& operator=(const WindowsGraphicsCaptureSource&) = delete;

    SourceId id() const noexcept override { return id_; }
    Result<void> start(const CaptureConfig& config) override;
    Result<void> set_target(CaptureTarget target);
    Result<void> stop() override;
    SourceStatus status() const override { return status_; }
    std::optional<CapturedFrame> acquire_frame() override;

private:
    FramePool& pool_;
    SourceId id_{SourceId::generate()};
    CaptureConfig config_{};
    CaptureTarget target_{};
    SourceStatus status_{};
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
