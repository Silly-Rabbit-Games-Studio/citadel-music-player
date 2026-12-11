#include "rabbitstudio/project/project_store.hpp"

namespace rabbitstudio {

Result<Project> ProjectStore::migrate(Project project, std::uint32_t target_schema) const {
    if (project.schema_version > target_schema) {
        return Error{ErrorCode::Unsupported, "Project schema cannot be downgraded"};
    }

    while (project.schema_version < target_schema) {
        if (project.schema_version == 0) {
            project.schema_version = 1;
            continue;
        }
        return Error{ErrorCode::Unsupported, "Unknown project schema migration"};
    }

    return project;
}

}  // namespace rabbitstudio
