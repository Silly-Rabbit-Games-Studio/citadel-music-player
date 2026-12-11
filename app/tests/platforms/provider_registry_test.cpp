#include <gtest/gtest.h>

#include "rabbitstudio/platforms/provider_registry.hpp"

namespace rabbitstudio {

TEST(ProviderRegistryTest, AuditedCoreProvidersAreAvailable) {
    const auto registry = ProviderRegistry::load_test_registry();

    const auto twitch = registry.find("twitch");
    const auto youtube = registry.find("youtube");
    const auto kick = registry.find("kick");

    ASSERT_TRUE(twitch.has_value());
    ASSERT_TRUE(youtube.has_value());
    ASSERT_TRUE(kick.has_value());
    EXPECT_EQ(twitch.value().status, ProviderStatus::Active);
    EXPECT_EQ(youtube.value().status, ProviderStatus::Active);
}

TEST(ProviderRegistryTest, RetiredDliveAndTrovoAreNotConnectorCandidates) {
    const auto registry = ProviderRegistry::load_test_registry();

    EXPECT_FALSE(registry.find("dlive").has_value());
    EXPECT_FALSE(registry.find("trovo").has_value());
    EXPECT_FALSE(registry.find("kakao-tv").has_value());
}

TEST(ProviderRegistryTest, UnknownProviderReturnsNotFound) {
    const auto result = ProviderRegistry::load_test_registry().find("does-not-exist");

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::NotFound);
}

}  // namespace rabbitstudio
