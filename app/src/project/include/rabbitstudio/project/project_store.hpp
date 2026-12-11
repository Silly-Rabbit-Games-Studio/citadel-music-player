#pragma once

#include <cstdint>
#include <filesystem>

#include "rabbitstudio/project/model.hpp"

namespace rabbitstudio {

class ProjectStore {
public:
    Result<Project> load(const std::filesystem::path& package_path) const;
    Result<void> save_atomic(const std::filesystem::path& package_path,
                             const Project& project) const;
    Result<Project> migrate(Project project, std::uint32_t target_schema) const;
};

}  // namespace rabbitstudio
