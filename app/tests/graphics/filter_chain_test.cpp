#include <gtest/gtest.h>

#include "rabbitstudio/graphics/filter.hpp"

namespace rabbitstudio {

TEST(FilterChainTest, FiltersAreAppliedInAppendOrder) {
    FilterChain chain;
    const auto crop = FilterId{1};
    const auto color = FilterId{2};
    ASSERT_TRUE(chain.append(FilterDescriptor{crop, "Crop", false, 0.1F}).has_value());
    ASSERT_TRUE(chain.append(FilterDescriptor{color, "Color", false, 0.2F}).has_value());
    GpuTexture texture{1280, 720};

    const auto result = chain.process(texture);

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value().applied_filter_count, 2u);
    EXPECT_EQ(result.value().applied_filters[0], crop);
    EXPECT_EQ(result.value().applied_filters[1], color);
}

TEST(FilterChainTest, DuplicateAndUnknownFiltersAreRejected) {
    FilterChain chain;
    const auto filter = FilterDescriptor{FilterId{3}, "Blur", true, 1.5F};
    ASSERT_TRUE(chain.append(filter).has_value());

    EXPECT_FALSE(chain.append(filter).has_value());
    EXPECT_FALSE(chain.remove(FilterId{99}).has_value());
}

TEST(FilterChainTest, InvalidTextureIsRejected) {
    FilterChain chain;

    const auto result = chain.process(GpuTexture{0, 720});

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

}  // namespace rabbitstudio
