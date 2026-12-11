#include <gtest/gtest.h>

#include "rabbitstudio/runtime/frame_pool.hpp"

namespace rabbitstudio {

TEST(FramePoolTest, CapacityIsFixedAndExhaustionIsVisible) {
    FramePool pool(2, 64);
    auto first = pool.acquire();
    auto second = pool.acquire();
    auto third = pool.acquire();

    ASSERT_TRUE(first.valid());
    ASSERT_TRUE(second.valid());
    EXPECT_FALSE(third.valid());
}

TEST(FramePoolTest, LeaseReturnsSlotForReuse) {
    FramePool pool(1, 64);
    {
        auto lease = pool.acquire();
        ASSERT_TRUE(lease.valid());
        ASSERT_EQ(lease.bytes().size(), 64u);
        lease.bytes()[0] = std::byte{0x2A};
    }

    auto reused = pool.acquire();
    ASSERT_TRUE(reused.valid());
    EXPECT_EQ(reused.bytes()[0], std::byte{0x2A});
}

}  // namespace rabbitstudio
