#include "rabbitstudio/graphics/compositor.hpp"

#include <algorithm>
#include <cmath>

namespace rabbitstudio {
namespace {

std::uint8_t blend_channel(std::uint8_t bottom, std::uint8_t top, float opacity) noexcept {
    const float value = static_cast<float>(bottom) * (1.0F - opacity) +
                        static_cast<float>(top) * opacity;
    return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0l, 255l));
}

}  // namespace

Result<CompositedFrame> MockGpuDevice::compose(
    std::uint32_t width, std::uint32_t height, const std::vector<CompositionLayer>& layers) {
    CompositedFrame frame;
    frame.width = width;
    frame.height = height;
    frame.pixels.resize(static_cast<std::size_t>(width) * height);

    for (const CompositionLayer& layer : layers) {
        if (!layer.visible || layer.opacity <= 0.0F) {
            continue;
        }
        const float opacity = std::clamp(layer.opacity, 0.0F, 1.0F);
        for (Color& pixel : frame.pixels) {
            pixel.blue = blend_channel(pixel.blue, layer.color.blue, opacity);
            pixel.green = blend_channel(pixel.green, layer.color.green, opacity);
            pixel.red = blend_channel(pixel.red, layer.color.red, opacity);
            pixel.alpha = blend_channel(pixel.alpha, layer.color.alpha, opacity);
        }
    }

    return frame;
}

}  // namespace rabbitstudio
