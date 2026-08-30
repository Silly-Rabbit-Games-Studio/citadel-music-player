#include <memory>

#include <gtest/gtest.h>

#include "rabbitstudio/runtime/source_scheduler.hpp"

namespace rabbitstudio {
namespace {

class FakeSource final : public ISchedulableSource {
public:
    explicit FakeSource(SourceId id) : id_(id) {}

    SourceId source_id() const noexcept override { return id_; }
    Result<void> start() override {
        ++start_count;
        running_ = true;
        return {};
    }
    Result<void> stop() override {
        ++stop_count;
        running_ = false;
        return {};
    }
    bool running() const noexcept override { return running_; }

    int start_count{0};
    int stop_count{0};

private:
    SourceId id_;
    bool running_{false};
};

}  // namespace

TEST(SourceSchedulerTest, ActivatingSceneStartsOnlyItsSources) {
    SourceScheduler scheduler;
    const SceneId first_scene = SceneId::generate();
    const SceneId second_scene = SceneId::generate();
    auto first_source = std::make_shared<FakeSource>(SourceId::generate());
    auto second_source = std::make_shared<FakeSource>(SourceId::generate());

    scheduler.register_scene(first_scene, {first_source});
    scheduler.register_scene(second_scene, {second_source});
    ASSERT_TRUE(scheduler.activate(first_scene).has_value());

    EXPECT_EQ(first_source->start_count, 1);
    EXPECT_EQ(second_source->start_count, 0);
    EXPECT_TRUE(first_source->running());
}

TEST(SourceSchedulerTest, SceneSwitchStopsSourcesNoLongerReferenced) {
    SourceScheduler scheduler;
    const SceneId first_scene = SceneId::generate();
    const SceneId second_scene = SceneId::generate();
    auto first_source = std::make_shared<FakeSource>(SourceId::generate());
    auto second_source = std::make_shared<FakeSource>(SourceId::generate());

    scheduler.register_scene(first_scene, {first_source});
    scheduler.register_scene(second_scene, {second_source});
    ASSERT_TRUE(scheduler.activate(first_scene).has_value());
    ASSERT_TRUE(scheduler.activate(second_scene).has_value());

    EXPECT_EQ(first_source->stop_count, 1);
    EXPECT_EQ(second_source->start_count, 1);
    EXPECT_FALSE(first_source->running());
    EXPECT_TRUE(second_source->running());
}

}  // namespace rabbitstudio
