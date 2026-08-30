#pragma once

#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

class ISchedulableSource {
public:
    virtual ~ISchedulableSource() = default;
    virtual SourceId source_id() const noexcept = 0;
    virtual Result<void> start() = 0;
    virtual Result<void> stop() = 0;
    virtual bool running() const noexcept = 0;
};

class SourceScheduler {
public:
    void register_scene(SceneId scene_id,
                        std::vector<std::shared_ptr<ISchedulableSource>> sources);
    Result<void> activate(SceneId scene_id);
    Result<void> deactivate(SceneId scene_id);
    std::optional<SceneId> active_scene() const noexcept { return active_scene_; }

private:
    using SourceList = std::vector<std::shared_ptr<ISchedulableSource>>;

    ISchedulableSource* find_source(ISchedulableSource* pointer) const noexcept;

    std::unordered_map<SceneId, SourceList> scenes_;
    std::unordered_set<ISchedulableSource*> active_sources_;
    std::optional<SceneId> active_scene_;
};

}  // namespace rabbitstudio
