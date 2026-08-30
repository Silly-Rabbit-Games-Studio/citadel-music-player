#include <gtest/gtest.h>

#include "rabbitstudio/ui/profile_manager.hpp"

namespace rabbitstudio {

TEST(ProfilePanelTest, SwitchingProfilesChangesTheActiveProfile) {
    ProfileManager manager;
    const Profile first{ProfileId{1}, "Low CPU"};
    const Profile second{ProfileId{2}, "High Quality"};
    ASSERT_TRUE(manager.save(first).has_value());
    ASSERT_TRUE(manager.save(second).has_value());

    ASSERT_TRUE(manager.activate(second.id).has_value());

    ASSERT_NE(manager.active(), nullptr);
    EXPECT_EQ(manager.active()->name, "High Quality");
}

TEST(ProfilePanelTest, UnknownProfileCannotBeActivated) {
    ProfileManager manager;

    const auto result = manager.activate(ProfileId{99});

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::NotFound);
}

}  // namespace rabbitstudio
