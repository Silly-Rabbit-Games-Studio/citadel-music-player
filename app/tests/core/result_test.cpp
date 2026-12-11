#include <gtest/gtest.h>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

TEST(ResultTest, ErrorIsRetained) {
    Result<int> result = Error{ErrorCode::InvalidArgument, "bad value"};
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
    EXPECT_EQ(result.error().message, "bad value");
}

TEST(ResultTest, ValueIsRetained) {
    Result<int> result = 42;
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value(), 42);
}

}  // namespace rabbitstudio
