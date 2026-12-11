#include <gtest/gtest.h>

#include "rabbitstudio/graphics/compositor.hpp"

namespace rabbitstudio {

TEST(CompositorTest, SourcesAreCompositedInZOrder) {
    MockGpuDevice backend;
    GpuCompositor compositor(backend);
    const auto output = compositor.compose(
        1,
        1,
        {
            CompositionLayer{SourceId::generate(), Color{0, 0, 255, 255}, 1, 1.0F, true},
            CompositionLayer{SourceId::generate(), Color{255, 0, 0, 255}, 2, 1.0F, true},
        });

    ASSERT_TRUE(output.has_value());
    EXPECT_EQ(output.value().pixels.front(), (Color{255, 0, 0, 255}));
}

TEST(CompositorTest, InvisibleLayersDoNotReachOutput) {
    MockGpuDevice backend;
    GpuCompositor compositor(backend);
    const auto output = compositor.compose(
        1,
        1,
        {CompositionLayer{SourceId::generate(), Color{0, 0, 255, 255}, 1, 1.0F, false}});

    ASSERT_TRUE(output.has_value());
    EXPECT_EQ(output.value().pixels.front(), (Color{0, 0, 0, 0}));
}

TEST(CompositorTest, InvalidCanvasIsRejected) {
    MockGpuDevice backend;
    GpuCompositor compositor(backend);

    const auto output = compositor.compose(0, 1, {});
    ASSERT_FALSE(output.has_value());
    EXPECT_EQ(output.error().code, ErrorCode::InvalidArgument);
}

}  // namespace rabbitstudio
