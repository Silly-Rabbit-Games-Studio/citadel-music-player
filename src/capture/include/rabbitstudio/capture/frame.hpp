#pragma once

#include <cstdint>

#include "rabbitstudio/runtime/frame_pool.hpp"

namespace rabbitstudio {

enum class PixelFormat { Bgra8 };

struct FrameDescriptor {
    std::uint32_t width{0};
    std::uint32_t height{0};
    PixelFormat format{PixelFormat::Bgra8};
    std::uint64_t timestamp_ns{0};
};

struct CapturedFrame {
    FrameDescriptor descriptor;
    FrameLease lease;
};

}  // namespace rabbitstudio
