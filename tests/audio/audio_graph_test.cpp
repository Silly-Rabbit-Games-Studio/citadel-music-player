#include <gtest/gtest.h>

#include "rabbitstudio/audio/audio_graph.hpp"

namespace rabbitstudio {
namespace {

AudioConfig test_config() {
    return AudioConfig{48000, 2, 4};
}

AudioGraph fixture_graph_with_constant_sources() {
    const auto config = test_config();
    AudioGraph graph(config);
    EXPECT_TRUE(graph.add_source(AudioSourceId{1}, config).has_value());
    EXPECT_TRUE(graph.add_source(AudioSourceId{2}, config).has_value());
    EXPECT_TRUE(graph.set_source_constant(AudioSourceId{1}, 0.25F).has_value());
    EXPECT_TRUE(graph.set_source_constant(AudioSourceId{2}, 0.5F).has_value());
    return graph;
}

}  // namespace

TEST(AudioGraphTest, MutedSourceDoesNotReachMasterBus) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    ASSERT_TRUE(graph.set_mute(AudioSourceId{2}, true).has_value());

    AudioBlock output(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_NEAR(output.rms(), 0.25, 0.0001);
}

TEST(AudioGraphTest, GainIsAppliedBeforeMasterClipping) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    ASSERT_TRUE(graph.set_gain(AudioSourceId{2}, 0.5F).has_value());

    AudioBlock output(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_NEAR(output.rms(), 0.5, 0.0001);
}

TEST(AudioGraphTest, MasterBusClipsInsteadOfWrapping) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    ASSERT_TRUE(graph.set_source_constant(AudioSourceId{1}, 0.8F).has_value());
    ASSERT_TRUE(graph.set_source_constant(AudioSourceId{2}, 0.8F).has_value());

    AudioBlock output(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_FLOAT_EQ(output.sample(0, 0), 1.0F);
    EXPECT_FLOAT_EQ(output.sample(0, 1), 1.0F);
}

TEST(AudioGraphTest, RenderingReusesCallerOwnedBlockStorage) {
    auto graph = fixture_graph_with_constant_sources();
    const auto config = test_config();
    AudioBlock output(config);
    const auto* storage_before = output.data();

    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, output).has_value());

    EXPECT_EQ(output.data(), storage_before);
}

}  // namespace rabbitstudio
