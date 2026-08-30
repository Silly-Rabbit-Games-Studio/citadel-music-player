#include <gtest/gtest.h>

#include "rabbitstudio/plugins/plugin_host.hpp"

namespace rabbitstudio {

TEST(PluginPermissionTest, PluginRequestingTokensIsRejectedWithoutCapability) {
    const PluginManifest manifest{"token-plugin", 1, "windows", {PluginCapability::ProviderTokens}, 32, 2.0};

    const auto result = PluginHost::validate(manifest);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
}

TEST(PluginPermissionTest, FileUploadCapabilityIsDeniedByDefault) {
    const PluginManifest manifest{"upload-plugin", 1, "windows", {PluginCapability::FileUpload}, 32, 2.0};

    const auto result = PluginHost::validate(manifest);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
}

}  // namespace rabbitstudio
