#include <gtest/gtest.h>

#include "rabbitstudio/plugins/plugin_host.hpp"

namespace rabbitstudio {

TEST(PluginManifestTest, ValidManifestPassesValidation) {
    const PluginManifest manifest{"example-filter", 1, "windows", {PluginCapability::Filter}, 32, 2.0};

    const auto result = PluginHost::validate(manifest);

    EXPECT_TRUE(result.has_value());
}

TEST(PluginManifestTest, IncompatibleApiVersionIsRejected) {
    const PluginManifest manifest{"old-plugin", 99, "windows", {PluginCapability::Filter}, 32, 2.0};

    const auto result = PluginHost::validate(manifest);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Unsupported);
}

}  // namespace rabbitstudio
