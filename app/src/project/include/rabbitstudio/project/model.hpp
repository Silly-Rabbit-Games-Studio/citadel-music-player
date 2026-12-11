#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <QJsonObject>

#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

struct Scene {
    SceneId id;
    std::string name;
    std::vector<SourceId> source_ids;
};

struct Profile {
    ProfileId id;
    std::string name;
};

struct HotkeyBinding {
    std::string key;
    std::string command;
};

struct Project {
    std::uint32_t schema_version{1};
    std::string display_name{"Untitled Project"};
    std::vector<Scene> scenes;
    std::vector<Profile> profiles;
    std::vector<HotkeyBinding> hotkeys;
    QJsonObject unknown_manifest_fields;
};

Result<void> validate_project(const Project& project);

}  // namespace rabbitstudio
