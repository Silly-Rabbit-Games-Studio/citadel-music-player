#pragma once

#include <cstdint>
#include <vector>

#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

struct Color {
    std::uint8_t blue{0};
    std::uint8_t green{0};
    std::uint8_t red{0};
    std::uint8_t alpha{0};

    friend constexpr bool operator==(Color, Color) noexcept = default;
};

struct CompositionLayer {
    SourceId source_id;
    Color color;
    std::uint32_t z_order{0};
    float opacity{1.0F};
    bool visible{true};
};

struct CompositedFrame {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::vector<Color> pixels;
};

class IGpuDevice {
public:
    virtual ~IGpuDevice() = default;
    virtual Result<CompositedFrame> compose(std::uint32_t width,
                                            std::uint32_t height,
                                            const std::vector<CompositionLayer>& layers) = 0;
};

class GpuCompositor {
public:
    explicit GpuCompositor(IGpuDevice& device) noexcept : device_(device) {}

    Result<CompositedFrame> compose(std::uint32_t width,
                                    std::uint32_t height,
                                    std::vector<CompositionLayer> layers);

private:
    IGpuDevice& device_;
};

class MockGpuDevice final : public IGpuDevice {
public:
    Result<CompositedFrame> compose(std::uint32_t width,
                                    std::uint32_t height,
                                    const std::vector<CompositionLayer>& layers) override;
};

}  // namespace rabbitstudio
