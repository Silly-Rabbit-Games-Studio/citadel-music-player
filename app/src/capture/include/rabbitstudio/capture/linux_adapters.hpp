#pragma once

#include "rabbitstudio/capture/capture_source.hpp"

namespace rabbitstudio {

class LinuxPipeWirePortalCapture final : public ICaptureSource {
public:
    explicit LinuxPipeWirePortalCapture(FramePool& pool) noexcept : pool_(pool) {}

    SourceId id() const noexcept override { return id_; }
    Result<void> start(const CaptureConfig& config) override;
    Result<void> stop() override;
    SourceStatus status() const override { return status_; }
    std::optional<CapturedFrame> acquire_frame() override;

private:
    FramePool& pool_;
    SourceId id_{SourceId::generate()};
    SourceStatus status_{};
};

class LinuxX11Capture final : public ICaptureSource {
public:
    explicit LinuxX11Capture(FramePool& pool) noexcept : pool_(pool) {}

    SourceId id() const noexcept override { return id_; }
    Result<void> start(const CaptureConfig& config) override;
    Result<void> stop() override;
    SourceStatus status() const override { return status_; }
    std::optional<CapturedFrame> acquire_frame() override;

private:
    FramePool& pool_;
    SourceId id_{SourceId::generate()};
    SourceStatus status_{};
};

}  // namespace rabbitstudio
