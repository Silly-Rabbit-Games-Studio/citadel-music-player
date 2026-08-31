#include <gtest/gtest.h>

#include "rabbitstudio/platforms/provider_registry.hpp"
#include "rabbitstudio/release/acceptance.hpp"

namespace rabbitstudio {

TEST(AccountOutputTest, RetiredProvidersNeverBecomeReleaseConnectors) {
    const auto registry = ProviderRegistry::load_test_registry();
    const auto report = ReleaseAcceptance::run(AcceptanceProfile::standard_1080p60());

    EXPECT_FALSE(registry.find("dlive").has_value());
    EXPECT_FALSE(registry.find("trovo").has_value());
    EXPECT_FALSE(report.passed("provider_auth"));
    EXPECT_FALSE(report.passed("real_stream_output"));
}

}  // namespace rabbitstudio
