#include "rabbitstudio/ui/studio_window.hpp"

#include <filesystem>

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QUrl>
#include <QDesktopServices>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>

#include "rabbitstudio/platforms/medal_bridge.hpp"

namespace rabbitstudio {
namespace {

void add_provider_row(QFormLayout* layout,
                      QWidget* parent,
                      const char* object_name,
                      const QString& provider_name,
                      const QString& url,
                      const QString& action_text) {
    auto* button = new QPushButton(action_text, parent);
    button->setObjectName(object_name);
    button->setToolTip("Open the official provider page in your system browser");
    QObject::connect(button, &QPushButton::clicked, parent, [url]() {
        QDesktopServices::openUrl(QUrl(url));
    });
    layout->addRow(new QLabel(provider_name, parent), button);
}

QSettings app_settings() {
    return QSettings(QStringLiteral("Stilly Rabbit Studios"), QStringLiteral("Stilly Rabbit Studios Music Player"));
}

QString default_medal_folder() {
    auto folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (folder.isEmpty()) {
        folder = QDir::homePath() + QStringLiteral("/Videos");
    }
    return QDir(folder).filePath(QStringLiteral("Medal"));
}

}  // namespace

QWidget* create_connections_panel(StudioController& controller, QWidget* parent) {
    auto* panel = new QWidget(parent);
    panel->setObjectName("connections-panel");
    auto* layout = new QVBoxLayout(panel);

    auto* title = new QLabel("Connections", panel);
    title->setObjectName("connections-panel-label");
    layout->addWidget(title);

    auto* status = new QLabel("Sign in to choose a live destination", panel);
    status->setObjectName("connections-status-label");
    status->setWordWrap(true);
    layout->addWidget(status);

    auto* providers = new QFormLayout();
    providers->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    add_provider_row(providers, panel, "connect-youtube", "YouTube Live", "https://www.youtube.com/live", "Connect");
    add_provider_row(providers, panel, "connect-twitch", "Twitch", "https://www.twitch.tv", "Connect");
    add_provider_row(providers, panel, "connect-kick", "Kick", "https://kick.com", "Connect");
    add_provider_row(providers, panel, "connect-facebook", "Facebook Live", "https://www.facebook.com/live", "Connect");
    add_provider_row(providers, panel, "connect-tiktok", "TikTok Live", "https://www.tiktok.com/live", "Connect");
    add_provider_row(providers, panel, "connect-prime", "Prime Video", "https://www.primevideo.com", "Open");
    add_provider_row(providers, panel, "connect-medal", "Medal", "https://medal.tv", "Open");
    add_provider_row(providers, panel, "configure-rtmp", "Custom RTMP", "https://obsproject.com/kb/stream-connection", "Configure");
    layout->addLayout(providers);

    auto* medal_group = new QGroupBox("Medal Clips & Friends Live", panel);
    medal_group->setObjectName("medal-tools-group");
    auto* medal_layout = new QVBoxLayout(medal_group);
    auto* medal_note = new QLabel(
        "Medal can save clips, import recordings, and share live gameplay with friends. It is separate from public live destinations.",
        medal_group);
    medal_note->setObjectName("medal-tools-label");
    medal_note->setWordWrap(true);
    medal_layout->addWidget(medal_note);

    auto* medal_folder = new QLineEdit(medal_group);
    medal_folder->setObjectName("medal-folder-edit");
    const auto settings = app_settings();
    medal_folder->setText(settings.value("medal/folder", default_medal_folder()).toString());
    medal_folder->setPlaceholderText("Folder for clips and imported videos");
    auto* medal_folder_row = new QHBoxLayout();
    medal_folder_row->addWidget(medal_folder, 1);
    auto* choose_medal_folder = new QPushButton("Choose...", medal_group);
    choose_medal_folder->setObjectName("medal-folder-button");
    medal_folder_row->addWidget(choose_medal_folder);
    auto* create_medal_folder = new QPushButton("Create Folder...", medal_group);
    create_medal_folder->setObjectName("medal-create-folder-button");
    medal_folder_row->addWidget(create_medal_folder);
    auto* open_medal_folder = new QPushButton("Open Folder", medal_group);
    open_medal_folder->setObjectName("medal-open-folder-button");
    medal_folder_row->addWidget(open_medal_folder);
    medal_layout->addLayout(medal_folder_row);

    QObject::connect(choose_medal_folder, &QPushButton::clicked, medal_group, [medal_folder]() {
        const auto selected = QFileDialog::getExistingDirectory(
            medal_folder, "Choose the Medal clips folder", medal_folder->text());
        if (!selected.isEmpty()) {
            medal_folder->setText(selected);
            auto settings = app_settings();
            settings.setValue("medal/folder", selected);
        }
    });
    QObject::connect(medal_folder, &QLineEdit::editingFinished, medal_group, [medal_folder]() {
        if (!medal_folder->text().trimmed().isEmpty()) {
            auto settings = app_settings();
            settings.setValue("medal/folder", medal_folder->text().trimmed());
        }
    });
    QObject::connect(create_medal_folder, &QPushButton::clicked, medal_group, [medal_folder]() {
        const auto parent = QFileDialog::getExistingDirectory(
            medal_folder, "Choose where to create the Medal folder", medal_folder->text());
        if (parent.isEmpty()) {
            return;
        }
        bool accepted = false;
        const auto name = QInputDialog::getText(
            medal_folder, "Create Medal folder", "Folder name:", QLineEdit::Normal, "Medal Clips", &accepted);
        if (!accepted || name.trimmed().isEmpty()) {
            return;
        }
        const auto folder = QDir(parent).filePath(name.trimmed());
        if (!QDir().mkpath(folder)) {
            return;
        }
        medal_folder->setText(QDir(folder).absolutePath());
        auto settings = app_settings();
        settings.setValue("medal/folder", medal_folder->text());
    });

    auto* public_key = new QLineEdit(medal_group);
    public_key->setObjectName("medal-public-key-edit");
    public_key->setPlaceholderText("Medal public key for local clip triggers");
    medal_layout->addWidget(public_key);

    auto* clip_row = new QHBoxLayout();
    auto* duration = new QSpinBox(medal_group);
    duration->setObjectName("medal-clip-duration");
    duration->setRange(1, 600);
    duration->setValue(30);
    duration->setSuffix(" seconds");
    clip_row->addWidget(duration);
    auto* save_clip = new QPushButton("Save Clip", medal_group);
    save_clip->setObjectName("medal-save-clip-button");
    clip_row->addWidget(save_clip);
    auto* import_recording = new QPushButton("Send Clip to Medal", medal_group);
    import_recording->setObjectName("medal-import-recording-button");
    clip_row->addWidget(import_recording);
    clip_row->addStretch();
    medal_layout->addLayout(clip_row);

    auto* live_row = new QHBoxLayout();
    auto* live_sharing = new QPushButton("Open Medal Live", medal_group);
    live_sharing->setObjectName("medal-live-sharing-button");
    live_row->addWidget(live_sharing);
    auto* medal_status = new QLabel("Medal clip actions are ready when Medal is installed or signed in.", medal_group);
    medal_status->setObjectName("medal-tools-status-label");
    medal_status->setWordWrap(true);
    live_row->addWidget(medal_status, 1);
    medal_layout->addLayout(live_row);
    layout->addWidget(medal_group);

    auto* youtube_group = new QGroupBox("YouTube Full Recordings", panel);
    youtube_group->setObjectName("youtube-recording-tools-group");
    auto* youtube_layout = new QVBoxLayout(youtube_group);
    auto* youtube_note = new QLabel(
        "Use YouTube for full sessions. Rabbit Studio opens YouTube Studio and your recording folder; you approve the upload in the browser.",
        youtube_group);
    youtube_note->setWordWrap(true);
    youtube_layout->addWidget(youtube_note);
    auto* youtube_upload = new QPushButton("Upload Full Video to YouTube", youtube_group);
    youtube_upload->setObjectName("youtube-upload-recording-button");
    youtube_layout->addWidget(youtube_upload);
    layout->addWidget(youtube_group);

    QObject::connect(youtube_upload, &QPushButton::clicked, youtube_group, [&controller, status]() {
        const auto recording = controller.recording_output_path();
        const auto folder = recording.parent_path();
        if (!folder.empty()) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdWString(folder.wstring())));
        }
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://studio.youtube.com")));
        status->setText(
            "YouTube Studio and the recording folder opened. Choose the completed video in YouTube to approve the upload.");
    });

    QObject::connect(live_sharing, &QPushButton::clicked, medal_group, [medal_status]() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://medal.tv")));
        medal_status->setText("Medal opened. Use its Live sharing controls to share gameplay with friends.");
    });
    QObject::connect(save_clip, &QPushButton::clicked, medal_group,
                         [public_key, duration, medal_status]() {
                             if (public_key->text().trimmed().isEmpty()) {
                                 medal_status->setText("Enter the Medal public key to enable the local Save Clip trigger.");
                                 return;
                             }
                             MedalClipRequest request;
                             request.public_key = public_key->text().trimmed().toStdString();
                             request.event_id = "rabbitstudio-" + std::to_string(QDateTime::currentMSecsSinceEpoch());
                             request.event_name = "Stilly Rabbit Studios Music Player highlight";
                             request.duration_seconds = static_cast<std::uint32_t>(duration->value());
                             MedalLocalApiClient client;
                             const auto result = MedalBridge::trigger_clip(request, client);
                             medal_status->setText(result.has_value()
                                                   ? "Medal clip saved."
                                                   : QString("Medal clip failed: %1")
                                                         .arg(QString::fromStdString(result.error().message)));
                     });
    QObject::connect(open_medal_folder, &QPushButton::clicked, medal_group, [medal_folder, medal_status]() {
        const auto folder = QDir(medal_folder->text()).absolutePath();
        if (!QDir(folder).exists()) {
            medal_status->setText("Create or choose the Medal clips folder first.");
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    });
    QObject::connect(import_recording, &QPushButton::clicked, medal_group,
                     [&controller, medal_group, medal_folder, medal_status]() {
        const auto initial_path = QString::fromStdString(controller.recording_output_path().string());
        const auto source = QFileDialog::getOpenFileName(
            medal_group, "Choose a video clip for Medal", initial_path,
            "Video clips (*.mp4 *.mkv *.mov *.webm);;All files (*.*)");
        if (source.isEmpty()) {
            return;
        }
        if (medal_folder->text().trimmed().isEmpty()) {
            medal_status->setText("Choose or create the Medal clips folder first.");
            return;
        }
        const auto result = MedalBridge::export_recording(
            std::filesystem::path(source.toStdWString()), std::filesystem::path(medal_folder->text().toStdWString()),
            "Stilly Rabbit Studios Music Player Clip");
        medal_status->setText(result.has_value()
                                  ? QString("Recording copied to %1. Open Medal to finish the upload.")
                                        .arg(QString::fromStdString(result.value().string()))
                                  : QString("Medal import failed: %1")
                                        .arg(QString::fromStdString(result.error().message)));
    });
    layout->addStretch();
    return panel;
}

}  // namespace rabbitstudio
