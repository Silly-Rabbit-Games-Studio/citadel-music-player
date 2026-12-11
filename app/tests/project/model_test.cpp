#include <gtest/gtest.h>

#include "rabbitstudio/project/model.hpp"

namespace rabbitstudio {

TEST(ProjectModelTest, RejectsDuplicateSceneIds) {
    Project project;
    const SceneId id = SceneId::generate();
    project.scenes.push_back(Scene{id, "First", {}});
    project.scenes.push_back(Scene{id, "Duplicate", {}});

    const auto result = validate_project(project);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
}

TEST(ProjectModelTest, AcceptsProjectWithOneScene) {
    Project project;
    project.scenes.push_back(Scene{SceneId::generate(), "Main", {}});

    EXPECT_TRUE(validate_project(project).has_value());
}

}  // namespace rabbitstudio
