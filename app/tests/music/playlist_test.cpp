#include <gtest/gtest.h>

#include "rabbitstudio/music/playlist.hpp"

using rabbitstudio::music::Playlist;
using rabbitstudio::music::RepeatMode;
using rabbitstudio::music::Track;

namespace {
Track track(const char* id) { return Track{id, id, std::string{"/music/"} + id + ".mp3"}; }

Playlist three() {
    Playlist list;
    list.add({track("a"), track("b"), track("c")});
    return list;
}
}  // namespace

TEST(Playlist, StartsEmpty) {
    Playlist list;
    EXPECT_TRUE(list.empty());
    EXPECT_EQ(list.index(), -1);
    EXPECT_FALSE(list.current());
    EXPECT_FALSE(list.next());
    EXPECT_FALSE(list.previous());
}

TEST(Playlist, AddingSelectsFirstTrackAndSkipsDuplicates) {
    Playlist list = three();
    list.add({track("b"), track("d")});
    ASSERT_EQ(list.size(), 4u);
    EXPECT_EQ(list.index(), 0);
    EXPECT_EQ(list.current()->id, "a");
}

TEST(Playlist, AddingMoreKeepsCurrentTrack) {
    Playlist list = three();
    list.select(2);
    list.add({track("d")});
    EXPECT_EQ(list.current()->id, "c");
}

TEST(Playlist, SelectRejectsOutOfRange) {
    Playlist list = three();
    EXPECT_FALSE(list.select(-1));
    EXPECT_FALSE(list.select(3));
    EXPECT_EQ(list.select(1)->id, "b");
}

TEST(Playlist, NextStopsAtEndWithoutRepeat) {
    Playlist list = three();
    EXPECT_EQ(list.next()->id, "b");
    EXPECT_EQ(list.next()->id, "c");
    EXPECT_FALSE(list.next());
    EXPECT_EQ(list.current()->id, "c");
}

TEST(Playlist, RepeatAllWrapsBothWays) {
    Playlist list = three();
    list.set_repeat_mode(RepeatMode::All);
    EXPECT_EQ(list.previous()->id, "c");
    EXPECT_EQ(list.next()->id, "a");
}

TEST(Playlist, RepeatOneReplaysOnlyWhenTrackEnds) {
    Playlist list = three();
    list.set_repeat_mode(RepeatMode::One);
    EXPECT_EQ(list.next(true)->id, "a");
    EXPECT_EQ(list.next(false)->id, "b");
}

TEST(Playlist, ShuffleNeverRepeatsCurrentTrack) {
    Playlist list = three();
    double values[] = {0.0, 0.0, 0.9};
    int call = 0;
    list.set_random([&] { return values[call++]; });
    list.set_shuffle(true);
    EXPECT_EQ(list.next()->id, "c");
    EXPECT_EQ(call, 3);
}

TEST(Playlist, ShuffleWithOneTrackAdvancesNormally) {
    Playlist list;
    list.add({track("a")});
    list.set_shuffle(true);
    EXPECT_FALSE(list.next());
}

TEST(Playlist, RemoveKeepsTheRightTrackSelected) {
    Playlist list = three();
    list.select(2);
    list.remove(0);
    EXPECT_EQ(list.current()->id, "c");
    list.remove(1);
    ASSERT_EQ(list.size(), 1u);
    EXPECT_EQ(list.current()->id, "b");
    list.remove(0);
    EXPECT_TRUE(list.empty());
    EXPECT_EQ(list.index(), -1);
}

TEST(Playlist, ClearResetsEverything) {
    Playlist list = three();
    list.clear();
    EXPECT_TRUE(list.empty());
    EXPECT_EQ(list.index(), -1);
}
