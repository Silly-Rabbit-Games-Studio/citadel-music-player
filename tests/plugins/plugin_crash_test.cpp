#include <gtest/gtest.h>

#include "rabbitstudio/plugins/plugin_host.hpp"

namespace rabbitstudio {

TEST(PluginCrashTest, CrashedPluginIsDisabledAndReported) {
    PluginHost host;
    const PluginManifest manifest{"crashy-plugin", 1, "windows", {PluginCapability::Filter}, 32, 2.0};
    ASSERT_TRUE(host.load(manifest).has_value());

    ASSERT_TRUE(host.record_crash(PluginId{"crashy-plugin"}).has_value());

    const auto state = host.state(PluginId{"crashy-plugin"});
    EXPECT_EQ(state, PluginState::Disabled);
    EXPECT_EQ(host.disable_reason(PluginId{"crashy-plugin"}), DisableReason::Crashed);
}

}  // namespace rabbitstudio
