#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "rabbitstudio/capture/frame.hpp"
#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

enum class CaptureTargetKind { PrimaryDisplay, Window, ForegroundWindow };

struct CaptureTarget {
    CaptureTargetKind kind{CaptureTargetKind::PrimaryDisplay};
    std::uint64_t native_id{0};
};

enum class SourceStatusKind {
    Stopped,
    Starting,
    Running,
    Degraded,
    Stopping,
    PermissionRequired,
    DeviceUnavailable,
    DriverUnsupported,
    FrameStalled,
};

struct SourceStatus {
    SourceStatusKind kind{SourceStatusKind::Stopped};
    std::string message;
};

struct CaptureConfig {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::uint32_t frames_per_second{0};
    PixelFormat format{PixelFormat::Bgra8};

    static CaptureConfig test_1080p60(std::uint32_t width = 1920,
                                      std::uint32_t height = 1080) {
        return CaptureConfig{width, height, 60, PixelFormat::Bgra8};
    }
};

class ICaptureSource {
public:
    virtual ~ICaptureSource() = default;
    virtual SourceId id() const noexcept = 0;
    virtual Result<void> start(const CaptureConfig&) = 0;
    virtual Result<void> stop() = 0;
    virtual SourceStatus status() const = 0;
    virtual std::optional<CapturedFrame> acquire_frame() = 0;
};

class SyntheticVideoSource final : public ICaptureSource {
public:
    explicit SyntheticVideoSource(FramePool& pool) noexcept : pool_(pool) {}

    SourceId id() const noexcept override { return id_; }
    Result<void> start(const CaptureConfig& config) override;
    Result<void> stop() override;
    SourceStatus status() const override { return status_; }
    std::optional<CapturedFrame> acquire_frame() override;

private:
    FramePool& pool_;
    SourceId id_{SourceId::generate()};
    CaptureConfig config_{};
    SourceStatus status_{};
    std::uint64_t next_timestamp_ns_{0};
};

}  // namespace rabbitstudio
