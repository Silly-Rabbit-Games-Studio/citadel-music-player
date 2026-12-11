#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>

#include "rabbitstudio/output/encoder.hpp"

namespace rabbitstudio {

class WindowsMediaFoundationRecorder final {
public:
    WindowsMediaFoundationRecorder();
    ~WindowsMediaFoundationRecorder();

    WindowsMediaFoundationRecorder(const WindowsMediaFoundationRecorder&) = delete;
    WindowsMediaFoundationRecorder& operator=(const WindowsMediaFoundationRecorder&) = delete;

    Result<void> open(const std::filesystem::path& path, const EncoderConfig& config);
    Result<void> push_bgra_frame(std::span<const std::byte> pixels, std::uint64_t timestamp_ns);
    Result<void> push_interleaved_audio(std::span<const float> samples, std::uint64_t timestamp_ns);
    Result<void> finish();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rabbitstudio
