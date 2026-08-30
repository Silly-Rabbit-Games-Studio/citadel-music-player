#include "rabbitstudio/runtime/source_scheduler.hpp"

#include <unordered_set>

namespace rabbitstudio {

void SourceScheduler::register_scene(
    SceneId scene_id, std::vector<std::shared_ptr<ISchedulableSource>> sources) {
    scenes_[scene_id] = std::move(sources);
}

Result<void> SourceScheduler::activate(SceneId scene_id) {
    const auto scene = scenes_.find(scene_id);
    if (scene == scenes_.end()) {
        return Error{ErrorCode::NotFound, "Scene is not registered"};
    }

    std::unordered_set<ISchedulableSource*> desired_sources;
    desired_sources.reserve(scene->second.size());
    for (const auto& source : scene->second) {
        desired_sources.insert(source.get());
    }

    for (auto iterator = active_sources_.begin(); iterator != active_sources_.end();) {
        if (desired_sources.contains(*iterator)) {
            ++iterator;
            continue;
        }
        const auto stop_result = find_source(*iterator)->stop();
        if (!stop_result.has_value()) {
            return stop_result.error();
        }
        iterator = active_sources_.erase(iterator);
    }

    for (const auto& source : scene->second) {
        if (active_sources_.contains(source.get())) {
            continue;
        }
        const auto start_result = source->start();
        if (!start_result.has_value()) {
            return start_result.error();
        }
        active_sources_.insert(source.get());
    }

    active_scene_ = scene_id;
    return {};
}

Result<void> SourceScheduler::deactivate(SceneId scene_id) {
    if (!active_scene_.has_value() || active_scene_.value() != scene_id) {
        return {};
    }

    const auto scene = scenes_.find(scene_id);
    if (scene == scenes_.end()) {
        return Error{ErrorCode::NotFound, "Scene is not registered"};
    }

    for (const auto& source : scene->second) {
        if (!active_sources_.contains(source.get())) {
            continue;
        }
        const auto stop_result = source->stop();
        if (!stop_result.has_value()) {
            return stop_result.error();
        }
        active_sources_.erase(source.get());
    }

    active_scene_.reset();
    return {};
}

ISchedulableSource* SourceScheduler::find_source(ISchedulableSource* pointer) const noexcept {
    for (const auto& [scene_id, sources] : scenes_) {
        static_cast<void>(scene_id);
        for (const auto& source : sources) {
            if (source.get() == pointer) {
                return source.get();
            }
        }
    }
    return nullptr;
}

}  // namespace rabbitstudio
