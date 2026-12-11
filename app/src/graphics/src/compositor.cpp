#include "rabbitstudio/graphics/compositor.hpp"

#include <algorithm>

namespace rabbitstudio {

Result<CompositedFrame> GpuCompositor::compose(
    std::uint32_t width, std::uint32_t height, std::vector<CompositionLayer> layers) {
    if (width == 0 || height == 0) {
        return Error{ErrorCode::InvalidArgument, "Composition canvas dimensions must be positive"};
    }

    std::stable_sort(layers.begin(), layers.end(), [](const auto& left, const auto& right) {
        return left.z_order < right.z_order;
    });
    return device_.compose(width, height, layers);
}

}  // namespace rabbitstudio
