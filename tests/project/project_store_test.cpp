#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include <QJsonDocument>
#include <QJsonObject>

#include "rabbitstudio/project/project_store.hpp"

namespace rabbitstudio {
namespace {

class ProjectStoreTest : public ::testing::Test {
protected:
    void SetUp() override {
        root_ = std::filesystem::temp_directory_path() / "rabbitstudio-project-store-test";
        std::filesystem::remove_all(root_);
    }

    void TearDown() override { std::filesystem::remove_all(root_); }

    Project fixture() const {
        Project project;
        project.display_name = "Test Project";
        project.scenes.push_back(Scene{SceneId::generate(), "Main", {}});
        project.profiles.push_back(Profile{ProfileId::generate(), "1080p60"});
        return project;
    }

    std::filesystem::path root_;
};

TEST_F(ProjectStoreTest, SaveThenLoadPreservesSceneAndSourceIds) {
    const Project input = fixture();
    ASSERT_TRUE(ProjectStore{}.save_atomic(root_, input).has_value());

    const auto loaded = ProjectStore{}.load(root_);
    ASSERT_TRUE(loaded.has_value());
    ASSERT_EQ(loaded.value().scenes.size(), 1u);
    EXPECT_EQ(loaded.value().scenes.front().id, input.scenes.front().id);
    EXPECT_EQ(loaded.value().display_name, input.display_name);
}

TEST_F(ProjectStoreTest, ValidReplacementCreatesBackupAndLoadsNewestProject) {
    Project first = fixture();
    ASSERT_TRUE(ProjectStore{}.save_atomic(root_, first).has_value());

    Project second = fixture();
    second.display_name = "Updated Project";
    ASSERT_TRUE(ProjectStore{}.save_atomic(root_, second).has_value());

    EXPECT_TRUE(std::filesystem::exists(root_ / "backups"));
    const auto loaded = ProjectStore{}.load(root_);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded.value().display_name, "Updated Project");
}

TEST_F(ProjectStoreTest, UnknownManifestFieldsSurviveRoundTrip) {
    ASSERT_TRUE(ProjectStore{}.save_atomic(root_, fixture()).has_value());
    const auto manifest_path = root_ / "manifest.json";

    std::ifstream input(manifest_path);
    const QJsonObject original = QJsonDocument::fromJson(
        QByteArray::fromStdString(std::string(std::istreambuf_iterator<char>(input), {}))).object();
    input.close();

    QJsonObject with_future_field = original;
    with_future_field.insert("future_flag", true);
    std::ofstream output(manifest_path, std::ios::trunc);
    output << QJsonDocument(with_future_field).toJson(QJsonDocument::Compact).toStdString();
    output.close();

    auto loaded = ProjectStore{}.load(root_);
    ASSERT_TRUE(loaded.has_value());
    ASSERT_TRUE(ProjectStore{}.save_atomic(root_, loaded.value()).has_value());

    std::ifstream round_trip(root_ / "manifest.json");
    const QJsonObject result = QJsonDocument::fromJson(
        QByteArray::fromStdString(std::string(std::istreambuf_iterator<char>(round_trip), {}))).object();
    EXPECT_TRUE(result.value("future_flag").toBool());
}

}  // namespace
}  // namespace rabbitstudio
