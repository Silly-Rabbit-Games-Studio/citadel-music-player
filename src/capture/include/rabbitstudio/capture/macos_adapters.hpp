#pragma once

#include "rabbitstudio/capture/capture_source.hpp"

namespace rabbitstudio {

class MacScreenCapture final : public ICaptureSource {
public:
    explicit MacScreenCapture(FramePool& pool) noexcept : pool_(pool) {}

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
