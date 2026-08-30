#include "rabbitstudio/project/project_store.hpp"

#include <chrono>
#include <fstream>
#include <system_error>
#include <unordered_set>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QString>

namespace rabbitstudio {
namespace {

constexpr std::uint32_t kCurrentSchema = 1;

QString to_qstring(const std::string& value) { return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size())); }
std::string to_std_string(const QString& value) { return value.toUtf8().toStdString(); }

Result<QJsonObject> read_object(const std::filesystem::path& path) {
    QFile file(to_qstring(path.string()));
    if (!file.open(QIODevice::ReadOnly)) {
        return Error{ErrorCode::Io, "Cannot open project file: " + path.string()};
    }

    QJsonParseError parse_error{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parse_error);
    if (parse_error.error != QJsonParseError::NoError || !document.isObject()) {
        return Error{ErrorCode::InvalidArgument, "Invalid JSON object: " + path.string()};
    }
    return document.object();
}

Result<void> write_document(const std::filesystem::path& path, const QJsonDocument& document) {
    QSaveFile file(to_qstring(path.string()));
    if (!file.open(QIODevice::WriteOnly)) {
        return Error{ErrorCode::Io, "Cannot write project file: " + path.string()};
    }
    if (file.write(document.toJson(QJsonDocument::Indented)) < 0 || !file.commit()) {
        return Error{ErrorCode::Io, "Cannot commit project file: " + path.string()};
    }
    return {};
}

Result<std::uint64_t> read_id(const QJsonValue& value, const std::string& field) {
    bool ok = false;
    const auto id = value.toString().toULongLong(&ok);
    if (!ok || id == 0) {
        return Error{ErrorCode::InvalidArgument, "Invalid project ID field: " + field};
    }
    return id;
}

QJsonObject scene_to_json(const Scene& scene) {
    QJsonArray source_ids;
    for (const SourceId source_id : scene.source_ids) {
        source_ids.append(QString::number(static_cast<qulonglong>(source_id.value())));
    }

    QJsonObject object;
    object.insert("id", QString::number(static_cast<qulonglong>(scene.id.value())));
    object.insert("name", to_qstring(scene.name));
    object.insert("source_ids", source_ids);
    return object;
}

Result<Scene> scene_from_json(const QJsonObject& object) {
    const auto id = read_id(object.value("id"), "scene.id");
    if (!id.has_value()) {
        return id.error();
    }

    Scene scene{SceneId{id.value()}, to_std_string(object.value("name").toString()), {}};
    const QJsonArray source_ids = object.value("source_ids").toArray();
    scene.source_ids.reserve(static_cast<std::size_t>(source_ids.size()));
    for (const QJsonValue& source_value : source_ids) {
        const auto source_id = read_id(source_value, "scene.source_ids");
        if (!source_id.has_value()) {
            return source_id.error();
        }
        scene.source_ids.emplace_back(SourceId{source_id.value()});
    }
    return scene;
}

QJsonObject profile_to_json(const Profile& profile) {
    QJsonObject object;
    object.insert("id", QString::number(static_cast<qulonglong>(profile.id.value())));
    object.insert("name", to_qstring(profile.name));
    return object;
}

Result<Profile> profile_from_json(const QJsonObject& object) {
    const auto id = read_id(object.value("id"), "profile.id");
    if (!id.has_value()) {
        return id.error();
    }
    return Profile{ProfileId{id.value()}, to_std_string(object.value("name").toString())};
}

QJsonObject manifest_for(const Project& project) {
    QJsonObject manifest = project.unknown_manifest_fields;
    manifest.insert("schema_version", static_cast<int>(project.schema_version));
    manifest.insert("display_name", to_qstring(project.display_name));
    return manifest;
}

}  // namespace

Result<void> validate_project(const Project& project) {
    if (project.display_name.empty()) {
        return Error{ErrorCode::InvalidArgument, "Project display name cannot be empty"};
    }

    std::unordered_set<std::uint64_t> scene_ids;
    for (const Scene& scene : project.scenes) {
        if (scene.id.value() == 0 || !scene_ids.insert(scene.id.value()).second) {
            return Error{ErrorCode::InvalidArgument, "Project contains duplicate or empty scene IDs"};
        }
    }

    std::unordered_set<std::uint64_t> profile_ids;
    for (const Profile& profile : project.profiles) {
        if (profile.id.value() == 0 || !profile_ids.insert(profile.id.value()).second) {
            return Error{ErrorCode::InvalidArgument, "Project contains duplicate or empty profile IDs"};
        }
    }

    return {};
}

Result<Project> ProjectStore::load(const std::filesystem::path& package_path) const {
    const auto manifest = read_object(package_path / "manifest.json");
    if (!manifest.has_value()) {
        return manifest.error();
    }

    Project project;
    project.schema_version = static_cast<std::uint32_t>(manifest.value().value("schema_version").toInt(0));
    project.display_name = to_std_string(manifest.value().value("display_name").toString());
    project.unknown_manifest_fields = manifest.value();
    project.unknown_manifest_fields.remove("schema_version");
    project.unknown_manifest_fields.remove("display_name");

    QFile scenes_file(to_qstring((package_path / "scenes.json").string()));
    if (scenes_file.open(QIODevice::ReadOnly)) {
        QJsonParseError parse_error{};
        const QJsonDocument scenes_document = QJsonDocument::fromJson(scenes_file.readAll(), &parse_error);
        if (parse_error.error != QJsonParseError::NoError || !scenes_document.isArray()) {
            return Error{ErrorCode::InvalidArgument, "Invalid scenes.json"};
        }
        for (const QJsonValue& scene_value : scenes_document.array()) {
            const auto scene = scene_from_json(scene_value.toObject());
            if (!scene.has_value()) {
                return scene.error();
            }
            project.scenes.push_back(scene.value());
        }
    } else {
        return Error{ErrorCode::Io, "Cannot open scenes.json"};
    }

    const std::filesystem::path profiles_path = package_path / "profiles";
    if (std::filesystem::exists(profiles_path)) {
        for (const auto& entry : std::filesystem::directory_iterator(profiles_path)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".json") {
                continue;
            }
            const auto profile_object = read_object(entry.path());
            if (!profile_object.has_value()) {
                return profile_object.error();
            }
            const auto profile = profile_from_json(profile_object.value());
            if (!profile.has_value()) {
                return profile.error();
            }
            project.profiles.push_back(profile.value());
        }
    }

    const auto migrated = migrate(project, kCurrentSchema);
    if (!migrated.has_value()) {
        return migrated.error();
    }
    const auto valid = validate_project(migrated.value());
    if (!valid.has_value()) {
        return valid.error();
    }
    return migrated.value();
}

Result<void> ProjectStore::save_atomic(const std::filesystem::path& package_path,
                                       const Project& project) const {
    const auto valid = validate_project(project);
    if (!valid.has_value()) {
        return valid.error();
    }

    std::error_code error;
    std::filesystem::create_directories(package_path.parent_path(), error);
    if (error) {
        return Error{ErrorCode::Io, "Cannot create project parent directory"};
    }

    const auto unique_id = SourceId::generate().value();
    const auto temporary_path = package_path.parent_path() /
                                (package_path.filename().string() + ".tmp-" + std::to_string(unique_id));
    const auto staging_path = package_path.parent_path() /
                              (package_path.filename().string() + ".old-" + std::to_string(unique_id));
    std::filesystem::remove_all(temporary_path, error);
    if (error) {
        return Error{ErrorCode::Io, "Cannot clear temporary project package"};
    }
    std::filesystem::create_directories(temporary_path / "profiles", error);
    std::filesystem::create_directories(temporary_path / "assets", error);
    if (error) {
        return Error{ErrorCode::Io, "Cannot create project package directories"};
    }

    if (std::filesystem::exists(package_path)) {
        const auto backup_path = temporary_path / "backups" /
                                 ("backup-" + std::to_string(unique_id) + ".rabbitstudio");
        std::filesystem::create_directories(backup_path.parent_path(), error);
        std::filesystem::copy(package_path, backup_path,
                              std::filesystem::copy_options::recursive |
                                  std::filesystem::copy_options::overwrite_existing,
                              error);
        if (error) {
            std::filesystem::remove_all(temporary_path);
            return Error{ErrorCode::Io, "Cannot create project backup"};
        }
    }

    auto result = write_document(temporary_path / "manifest.json",
                                 QJsonDocument(manifest_for(project)));
    if (!result.has_value()) {
        std::filesystem::remove_all(temporary_path);
        return result.error();
    }

    QJsonArray scenes;
    for (const Scene& scene : project.scenes) {
        scenes.append(scene_to_json(scene));
    }
    result = write_document(temporary_path / "scenes.json", QJsonDocument(scenes));
    if (!result.has_value()) {
        std::filesystem::remove_all(temporary_path);
        return result.error();
    }

    for (const Profile& profile : project.profiles) {
        result = write_document(temporary_path / "profiles" /
                                    (std::to_string(profile.id.value()) + ".json"),
                                QJsonDocument(profile_to_json(profile)));
        if (!result.has_value()) {
            std::filesystem::remove_all(temporary_path);
            return result.error();
        }
    }

    result = write_document(temporary_path / "hotkeys.json", QJsonDocument(QJsonArray{}));
    if (!result.has_value()) {
        std::filesystem::remove_all(temporary_path);
        return result.error();
    }
    result = write_document(temporary_path / "providers.json", QJsonDocument(QJsonObject{}));
    if (!result.has_value()) {
        std::filesystem::remove_all(temporary_path);
        return result.error();
    }

    std::filesystem::remove_all(staging_path, error);
    if (error) {
        std::filesystem::remove_all(temporary_path);
        return Error{ErrorCode::Io, "Cannot clear project staging path"};
    }

    if (std::filesystem::exists(package_path)) {
        std::filesystem::rename(package_path, staging_path, error);
        if (error) {
            std::filesystem::remove_all(temporary_path);
            return Error{ErrorCode::Io, "Cannot stage previous project package"};
        }
    }

    std::filesystem::rename(temporary_path, package_path, error);
    if (error) {
        if (std::filesystem::exists(staging_path)) {
            std::filesystem::rename(staging_path, package_path);
        }
        std::filesystem::remove_all(temporary_path);
        return Error{ErrorCode::Io, "Cannot promote new project package"};
    }

    std::filesystem::remove_all(staging_path, error);
    if (error) {
        return Error{ErrorCode::Io, "Cannot remove old project staging package"};
    }
    return {};
}

}  // namespace rabbitstudio
