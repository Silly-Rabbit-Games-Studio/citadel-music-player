#include <gtest/gtest.h>

#include "rabbitstudio/project/project_store.hpp"

namespace rabbitstudio {

TEST(MigrationTest, VersionZeroProjectMigratesToVersionOne) {
    Project project;
    project.schema_version = 0;
    project.display_name = "Legacy";

    const auto result = ProjectStore{}.migrate(project, 1);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value().schema_version, 1u);
    EXPECT_EQ(result.value().display_name, "Legacy");
}

TEST(MigrationTest, NewerProjectCannotBeDowngraded) {
    Project project;
    project.schema_version = 2;

    const auto result = ProjectStore{}.migrate(project, 1);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::Unsupported);
}

}  // namespace rabbitstudio
