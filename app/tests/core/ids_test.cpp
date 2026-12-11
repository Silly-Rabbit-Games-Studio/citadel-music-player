#include <gtest/gtest.h>

#include "rabbitstudio/core/ids.hpp"

namespace rabbitstudio {

TEST(IdsTest, GeneratedIdsAreNonZeroAndDistinct) {
    const auto first = SourceId::generate();
    const auto second = SourceId::generate();
    EXPECT_NE(first, SourceId{});
    EXPECT_NE(first, second);
}

TEST(IdsTest, DifferentIdTypesDoNotCompareEqual) {
    const auto source = SourceId::generate();
    const auto scene = SceneId::generate();
    EXPECT_NE(source.value(), scene.value());
}

}  // namespace rabbitstudio
