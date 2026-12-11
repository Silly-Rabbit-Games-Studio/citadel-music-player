#include <gtest/gtest.h>

#include "rabbitstudio/audio/audio_graph.hpp"

namespace rabbitstudio {

TEST(AudioTimingTest, PositiveSyncOffsetDelaysASourceUntilItsClockCatchesUp) {
    const AudioConfig config{48000, 2, 4};
    AudioGraph graph(config);
    ASSERT_TRUE(graph.add_source(AudioSourceId{10}, config).has_value());
    ASSERT_TRUE(graph.set_source_constant(AudioSourceId{10}, 1.0F).has_value());
    ASSERT_TRUE(graph.set_sync_offset(AudioSourceId{10}, std::chrono::milliseconds{10}).has_value());

    AudioBlock before_offset(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{0}, before_offset).has_value());
    EXPECT_FLOAT_EQ(before_offset.sample(0, 0), 0.0F);

    AudioBlock after_offset(config);
    ASSERT_TRUE(graph.render_block(AudioTimestamp{10000}, after_offset).has_value());
    EXPECT_FLOAT_EQ(after_offset.sample(0, 0), 1.0F);
}

TEST(AudioTimingTest, RenderRejectsMismatchedBlockFormat) {
    const AudioConfig config{48000, 2, 4};
    AudioGraph graph(config);
    AudioBlock wrong_block(AudioConfig{44100, 2, 4});

    const auto result = graph.render_block(AudioTimestamp{0}, wrong_block);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

}  // namespace rabbitstudio
