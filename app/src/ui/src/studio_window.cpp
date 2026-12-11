#include "rabbitstudio/ui/studio_window.hpp"
#include "rabbitstudio/ui/music_panel.hpp"
#include "rabbitstudio/ui/watch_panel.hpp"

#include <filesystem>

#include <QByteArray>
#include <QHBoxLayout>
#include <QLabel>
#include <QDesktopServices>
#include <QDir>
#include <QDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QAction>
#include <QCheckBox>
#include <QCoreApplication>
#include <QIcon>
#include <QMessageBox>
#include <QComboBox>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QSaveFile>
#include <QSpinBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStringList>
#include <QVector>
#include <QMediaPlayer>
#include <QScrollArea>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QStandardPaths>
#include <QProcess>
#include <QVBoxLayout>
#include <QWidget>

#include "rabbitstudio/platforms/medal_bridge.hpp"
#include "rabbitstudio/audio/device_discovery.hpp"

// Q_INIT_RESOURCE must be used outside any namespace.
static void init_rabbitstudio_ui_resources() { Q_INIT_RESOURCE(rabbitstudio_ui); }

namespace rabbitstudio {
namespace {
constexpr auto kAppOrganization = "Silly Rabbit Games Studio";
constexpr auto kAppName = "Silly Rabbit Music Player";
constexpr auto kUpdateUrl = "https://github.com/Silly-Rabbit-Games-Studio/silly-rabbit-music-player/releases/latest";
constexpr auto kUpdateFeedUrl =
    "https://api.github.com/repos/Silly-Rabbit-Games-Studio/silly-rabbit-music-player/releases/latest";
constexpr auto kUpdateIntervalHours = 24;
constexpr auto kAppVersion = RABBITSTUDIO_APP_VERSION;

QString app_display_name() {
    return QString::fromLatin1(kAppName);
}

QAction* add_menu_action(QMenu* menu, const QString& text, const char* object_name, bool checkable = false) {
    auto* action = menu->addAction(text);
    action->setObjectName(object_name);
    action->setCheckable(checkable);
    return action;
}

QSettings app_settings() {
    return QSettings(QString::fromLatin1(kAppOrganization), QString::fromLatin1(kAppName));
}

QVector<int> parse_version_tokens(const QString& version) {
    QVector<int> tokens;
    const auto normalized = version.trimmed().startsWith('v') ? version.trimmed().mid(1) : version.trimmed();
    const auto parts = normalized.split('.', Qt::SkipEmptyParts);
    tokens.reserve(parts.size());
    for (const auto& part : parts) {
        bool ok = false;
        const int value = part.toInt(&ok, 10);
        tokens.push_back(ok ? value : 0);
    }
    return tokens;
}

bool is_version_newer(const QString& remote_version, const QString& local_version) {
    const auto remote = parse_version_tokens(remote_version);
    const auto local = parse_version_tokens(local_version);
    const int count = qMax(remote.size(), local.size());
    for (int index = 0; index < count; ++index) {
        const int remote_token = index < remote.size() ? remote.at(index) : 0;
        const int local_token = index < local.size() ? local.at(index) : 0;
        if (remote_token > local_token) {
            return true;
        }
        if (remote_token < local_token) {
            return false;
        }
    }
    return false;
}

bool should_check_for_updates_now() {
    auto settings = app_settings();
    const auto last_check = QDateTime::fromString(
        settings.value("updates/last_checked").toString(), Qt::ISODate);
    if (!last_check.isValid()) {
        return true;
    }
    return last_check.secsTo(QDateTime::currentDateTime()) >= kUpdateIntervalHours * 60 * 60;
}

void remember_update_check_time() {
    auto settings = app_settings();
    settings.setValue("updates/last_checked", QDateTime::currentDateTime().toString(Qt::ISODate));
}

QWidget* create_transition_panel(QWidget* parent) {
    auto* panel = new QGroupBox("Scene Transitions", parent);
    panel->setObjectName("transitions-panel");
    auto* layout = new QVBoxLayout(panel);
    auto* transition = new QLabel("Fade     300 ms", panel);
    transition->setObjectName("transition-summary-label");
    layout->addWidget(transition);
    auto* buttons = new QHBoxLayout();
    buttons->addWidget(new QPushButton("+", panel));
    buttons->addWidget(new QPushButton("Remove", panel));
    buttons->addStretch();
    layout->addLayout(buttons);
    return panel;
}

QWidget* create_controls_panel(StudioController& controller, QWidget* parent) {
    auto* panel = new QGroupBox("Controls", parent);
    panel->setObjectName("controls-panel");
    auto* layout = new QVBoxLayout(panel);

    auto* stream_button = new QPushButton("Start Streaming", panel);
    stream_button->setObjectName("control-stream-button");
    auto* record_button = new QPushButton("Start Recording", panel);
    record_button->setObjectName("control-record-button");
    auto* replay_button = new QPushButton("Start Replay Buffer", panel);
    replay_button->setObjectName("replay-buffer-button");
    auto* studio_mode_button = new QPushButton("Studio Mode", panel);
    studio_mode_button->setObjectName("studio-mode-button");
    auto* settings_button = new QPushButton("Settings", panel);
    settings_button->setObjectName("settings-button");

    layout->addWidget(stream_button);
    layout->addWidget(record_button);
    layout->addWidget(replay_button);
    layout->addWidget(studio_mode_button);
    layout->addWidget(settings_button);

    QObject::connect(record_button, &QPushButton::clicked, panel, [&controller, record_button]() {
        if (controller.recording_state() == RecordingState::Running) {
            (void)controller.stop_recording();
            record_button->setText("Start Recording");
        } else {
            (void)controller.start_recording();
            record_button->setText("Stop Recording");
        }
    });
    QObject::connect(stream_button, &QPushButton::clicked, panel, [&controller, stream_button]() {
        if (controller.streaming()) {
            (void)controller.stop_stream(OutputId{1});
            stream_button->setText("Start Streaming");
        } else {
            (void)controller.start_stream(OutputId{1});
            stream_button->setText("Stop Streaming");
        }
    });
    QObject::connect(studio_mode_button, &QPushButton::clicked, panel, [studio_mode_button]() {
        const bool active = studio_mode_button->property("active").toBool();
        studio_mode_button->setProperty("active", !active);
        studio_mode_button->setText(active ? "Studio Mode" : "Studio Mode (On)");
    });
    QObject::connect(settings_button, &QPushButton::clicked, panel, [parent, &controller]() {
        auto* dialog = new QDialog(parent);
        dialog->setObjectName("settings-dialog");
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle("Silly Rabbit Music Player Settings");
        dialog->resize(760, 520);
        auto* layout = new QVBoxLayout(dialog);
        auto* tabs = new QTabWidget(dialog);
        const QStringList sections{"General", "Appearance", "Stream", "Output", "Audio", "Video", "Replay Buffer",
                                   "Hotkeys", "Advanced"};
        for (const auto& section : sections) {
            auto* page = new QWidget(tabs);
            auto* page_layout = new QVBoxLayout(page);
            page_layout->addWidget(new QLabel(section + " settings", page));
            if (section == "Stream") {
                auto* service = new QComboBox(page);
                service->setObjectName("stream-service-combo");
                service->addItems({
                    "Custom...", "Twitch", "YouTube Live", "YouTube - RTMPS", "Kick", "Facebook Live",
                    "Prime Video", "Amazon Prime Video",
                    "Restream.io", "Rumble", "TikTok Live", "SOOP Korea", "CHZZK", "OPENREC", "NimoTV", "LOCO",
                    "Rooter", "LANG LIVE", "X Live",
                    "Vaughn Live", "YouNow", "Douyin", "Picarto", "ON Live", "BIGO LIVE", "Douyu", "Zhanqi",
                    "Huya", "YY", "Bilibili Live", "17LIVE", "MixChannel", "Piczel.tv", "WHIP",
                    "Show All..."});
                auto* service_form = new QFormLayout();
                service_form->addRow("Service", service);
                page_layout->addLayout(service_form);

                auto* destination = new QGroupBox("Destination", page);
                auto* destination_form = new QFormLayout(destination);
                auto* server = new QLineEdit(destination);
                server->setObjectName("stream-server-edit");
                server->setPlaceholderText("rtmps://...");
                QObject::connect(service, &QComboBox::currentTextChanged, server,
                                 [server](const QString& selected) {
                                     if (selected == "Twitch") {
                                         server->setText("rtmps://live.twitch.tv:443/app");
                                     } else if (selected.startsWith("YouTube")) {
                                         server->setText("rtmps://a.rtmps.youtube.com/live2");
                                     } else if (selected == "Facebook Live") {
                                         server->setText("rtmps://live-api-s.facebook.com:443/rtmp");
                                     } else if (selected == "Prime Video" || selected == "Amazon Prime Video") {
                                         server->clear();
                                     } else {
                                         server->clear();
                                     }
                                 });
                auto* stream_key = new QLineEdit(destination);
                stream_key->setObjectName("stream-key-edit");
                stream_key->setEchoMode(QLineEdit::Password);
                stream_key->setPlaceholderText("Used for this session; never saved to settings");
                auto* show_key = new QPushButton("Show", destination);
                show_key->setObjectName("show-stream-key-button");
                QObject::connect(show_key, &QPushButton::clicked, destination, [stream_key, show_key]() {
                    const bool hidden = stream_key->echoMode() == QLineEdit::Password;
                    stream_key->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
                    show_key->setText(hidden ? "Hide" : "Show");
                });
                auto* stream_key_row = new QHBoxLayout();
                stream_key_row->addWidget(stream_key, 1);
                stream_key_row->addWidget(show_key);
                destination_form->addRow("Server", server);
                destination_form->addRow("Stream Key", stream_key_row);
                page_layout->addWidget(destination);

                auto* actions = new QHBoxLayout();
                auto* connect_account = new QPushButton("Connect Account (recommended)", page);
                connect_account->setObjectName("connect-account-button");
                auto* use_stream_key = new QPushButton("Use Stream Key", page);
                use_stream_key->setObjectName("use-stream-key-button");
                actions->addWidget(connect_account);
                actions->addWidget(use_stream_key);
                actions->addStretch();
                page_layout->addLayout(actions);

                auto* stream_status = new QLabel(
                    "Account connection will use the provider's official browser authorization. No password is stored.", page);
                stream_status->setObjectName("stream-connection-status-label");
                stream_status->setWordWrap(true);
                page_layout->addWidget(stream_status);
                QObject::connect(connect_account, &QPushButton::clicked, page, [service, stream_status]() {
                    const auto selected = service->currentText();
                    const auto url = selected.startsWith("YouTube") ? QStringLiteral("https://www.youtube.com/live")
                                  : selected == "Twitch"        ? QStringLiteral("https://www.twitch.tv")
                                  : selected == "Kick"          ? QStringLiteral("https://kick.com")
                                  : selected == "Facebook Live" ? QStringLiteral("https://www.facebook.com/live")
                                  : selected == "TikTok Live"  ? QStringLiteral("https://www.tiktok.com/live")
                                  : selected == "Prime Video" || selected == "Amazon Prime Video"
                                              ? QStringLiteral("https://www.primevideo.com")
                                              : QStringLiteral("https://obsproject.com/kb/stream-connection");
                    QDesktopServices::openUrl(QUrl(url));
                    stream_status->setText("Browser opened. Provider OAuth credentials must be configured before a live account can be attached.");
                });
                QObject::connect(use_stream_key, &QPushButton::clicked, page,
                                 [service, server, stream_key, stream_status, &controller]() {
                                     OutputConfig config;
                                     config.kind = OutputKind::RtmpStream;
                                     config.encoder = EncoderConfig::test_h264_1080p60();
                                     config.endpoint = server->text().trimmed().toStdString();
                                     config.stream_key = stream_key->text().toStdString();
                                     const auto result = controller.configure_stream(config);
                                     if (!result.has_value()) {
                                         stream_status->setText(QString::fromStdString(result.error().message));
                                         return;
                                     }
                                     stream_status->setText(QString("%1 stream key is ready for this session. Press Start Streaming to connect; the key is not written to settings.")
                                                                .arg(service->currentText()));
                                 });
                page_layout->addWidget(new QCheckBox("Ignore provider recommendations", page));
            } else if (section == "Output") {
                auto* recording_format = new QComboBox(page);
                recording_format->setObjectName("recording-format-combo");
                recording_format->addItems({"MP4", "MKV (safer during crashes)", "MOV"});
                auto* encoder = new QComboBox(page);
                encoder->setObjectName("video-encoder-combo");
                encoder->addItems({"Hardware preferred", "H.264", "Software fallback"});
                auto* output_form = new QFormLayout();
                output_form->addRow("Recording Format", recording_format);
                output_form->addRow("Video Encoder", encoder);

                auto* recording_folder = new QLineEdit(page);
                recording_folder->setObjectName("recording-folder-edit");
                auto settings = app_settings();
                const auto stored_folder = settings.value("recording/folder").toString();
                const auto current_folder = stored_folder.isEmpty()
                                                ? QString::fromStdString(controller.recording_output_path().parent_path().string())
                                                : stored_folder;
                recording_folder->setText(current_folder);
                auto* recording_folder_row = new QHBoxLayout();
                recording_folder_row->addWidget(recording_folder, 1);
                auto* recording_folder_button = new QPushButton("Choose...", page);
                recording_folder_button->setObjectName("recording-folder-button");
                recording_folder_row->addWidget(recording_folder_button);
                output_form->addRow("Recording Folder", recording_folder_row);

                auto* split_recordings = new QCheckBox("Split long recordings into upload-sized parts", page);
                split_recordings->setObjectName("recording-split-enabled");
                split_recordings->setChecked(settings.value("recording/split-enabled", true).toBool());
                auto* split_hours = new QSpinBox(page);
                split_hours->setObjectName("recording-split-hours");
                split_hours->setRange(1, 12);
                split_hours->setValue(settings.value("recording/split-hours", 3).toInt());
                split_hours->setSuffix(" hours");
                output_form->addRow(split_recordings);
                output_form->addRow("Part Length", split_hours);
                QObject::connect(split_recordings, &QCheckBox::toggled, page, [split_hours](bool enabled) {
                    auto settings = app_settings();
                    settings.setValue("recording/split-enabled", enabled);
                    split_hours->setEnabled(enabled);
                });
                QObject::connect(split_hours, qOverload<int>(&QSpinBox::valueChanged), page, [](int hours) {
                    auto settings = app_settings();
                    settings.setValue("recording/split-hours", hours);
                });
                split_hours->setEnabled(split_recordings->isChecked());
                if (!stored_folder.isEmpty()) {
                    (void)controller.set_recording_output_folder(std::filesystem::path(stored_folder.toStdWString()));
                }
                QObject::connect(recording_folder_button, &QPushButton::clicked, page,
                                 [recording_folder, &controller]() {
                                     const auto selected = QFileDialog::getExistingDirectory(
                                         recording_folder, "Choose the Silly Rabbit Music Player recording folder",
                                         recording_folder->text());
                                     if (selected.isEmpty()) {
                                         return;
                                     }
                                     recording_folder->setText(selected);
                                     (void)controller.set_recording_output_folder(
                                         std::filesystem::path(selected.toStdWString()));
                                     auto settings = app_settings();
                                     settings.setValue("recording/folder", selected);
                                 });
                QObject::connect(recording_folder, &QLineEdit::editingFinished, page,
                                 [recording_folder, &controller]() {
                                     if (recording_folder->text().trimmed().isEmpty()) {
                                         return;
                                     }
                                     (void)controller.set_recording_output_folder(
                                         std::filesystem::path(recording_folder->text().trimmed().toStdWString()));
                                     auto settings = app_settings();
                                     settings.setValue("recording/folder", recording_folder->text().trimmed());
                                 });
                page_layout->addLayout(output_form);
                page_layout->addWidget(new QLabel("Recording format: MP4", page));
                page_layout->addWidget(new QLabel("Encoder: Hardware preferred", page));
                page_layout->addWidget(new QLabel("Quality: High quality / low CPU", page));
                auto* replay = new QPushButton("Replay Buffer Settings", page);
                replay->setObjectName("replay-buffer-button");
                page_layout->addWidget(replay);
            } else if (section == "Replay Buffer") {
                auto* enabled = new QCheckBox("Enable Replay Buffer", page);
                enabled->setObjectName("replay-buffer-enabled");
                page_layout->addWidget(enabled);
                page_layout->addWidget(new QLabel("Maximum replay time: 20 seconds", page));
                page_layout->addWidget(new QLabel("Estimated memory usage: bounded by the configured duration", page));
            } else if (section == "Audio") {
                const auto profile = detect_host_media_profile();
                page_layout->addWidget(new QLabel(
                    QString("Automatic audio backend: %1").arg(QString::fromStdString(profile.audio_backend)), page));
                auto* desktop_audio = new QComboBox(page);
                desktop_audio->setObjectName("desktop-audio-device-combo");
                auto* microphone = new QComboBox(page);
                microphone->setObjectName("microphone-device-combo");
                const auto detected = discover_native_audio_devices();
                if (detected.has_value()) {
                    for (const auto& device : detected.value()) {
                        auto* combo = device.kind == AudioDeviceKind::Output ? desktop_audio : microphone;
                        const auto label = QString::fromStdString(device.name) +
                                           (device.is_default ? QStringLiteral(" (Default)") : QString{});
                        combo->addItem(label, QString::fromStdString(device.id));
                    }
                }
                if (desktop_audio->count() == 0) desktop_audio->addItem("No active desktop audio device detected");
                if (microphone->count() == 0) microphone->addItem("No active microphone detected");
                const auto apply_audio_devices = [desktop_audio, microphone, &controller]() {
                    (void)controller.set_audio_device_ids(
                        desktop_audio->currentData().toString().toStdString(),
                        microphone->currentData().toString().toStdString());
                };
                QObject::connect(desktop_audio, qOverload<int>(&QComboBox::currentIndexChanged), page,
                                 [apply_audio_devices](int) { apply_audio_devices(); });
                QObject::connect(microphone, qOverload<int>(&QComboBox::currentIndexChanged), page,
                                 [apply_audio_devices](int) { apply_audio_devices(); });
                apply_audio_devices();
                auto* audio_devices = new QFormLayout();
                audio_devices->addRow("Desktop Audio", desktop_audio);
                audio_devices->addRow("Microphone", microphone);
                page_layout->addLayout(audio_devices);
                page_layout->addWidget(new QLabel("Sample rate: 48 kHz", page));
                page_layout->addWidget(new QLabel("Channels: Stereo", page));
            } else if (section == "Video") {
                page_layout->addWidget(new QLabel("Canvas: 1920x1080", page));
                page_layout->addWidget(new QLabel("Output: 1920x1080", page));
                page_layout->addWidget(new QLabel("Frame rate: 60 FPS", page));
            } else if (section == "Advanced") {
                page_layout->addWidget(new QLabel("Process priority: Normal", page));
                page_layout->addWidget(new QLabel("Preview throttles when the window is hidden", page));
                page_layout->addWidget(new QLabel("Target idle CPU: 0-5%", page));
            }
            page_layout->addStretch();
            tabs->addTab(page, section);
        }
        layout->addWidget(tabs);
        auto* close = new QPushButton("Close", dialog);
        QObject::connect(close, &QPushButton::clicked, dialog, &QDialog::close);
        layout->addWidget(close, 0, Qt::AlignRight);
        dialog->show();
    });
    return panel;
}

}  // namespace

StudioWindow::StudioWindow(StudioController& controller, QWidget* parent)
    : QMainWindow(parent), controller_(controller) {
    init_rabbitstudio_ui_resources();
    setObjectName("studio-window");
    setWindowTitle(app_display_name());
    setWindowIcon(QIcon(QStringLiteral(":/rabbitstudio/icons/rabbit-studio.ico")));
    resize(1100, 700);

    auto* file_menu = menuBar()->addMenu("&File");
    file_menu->setObjectName("file-menu");
    auto* new_action = add_menu_action(file_menu, "New...", "file-new-action");
    auto* save_action = add_menu_action(file_menu, "Save", "file-save-action");
    file_menu->addSeparator();
    add_menu_action(file_menu, "Exit", "file-exit-action");

    auto* edit_menu = menuBar()->addMenu("&Edit");
    edit_menu->setObjectName("edit-menu");
    add_menu_action(edit_menu, "Undo", "edit-undo-action");
    add_menu_action(edit_menu, "Redo", "edit-redo-action");

    auto* view_menu = menuBar()->addMenu("&View");
    view_menu->setObjectName("view-menu");
    add_menu_action(view_menu, "Reset UI", "view-reset-ui-action");
    add_menu_action(view_menu, "Fullscreen Interface    F11", "view-fullscreen-action");
    view_menu->addSeparator();
    add_menu_action(view_menu, "Scene List Mode", "view-scene-list-mode-action");
    add_menu_action(view_menu, "Dock Toolbars", "view-dock-toolbars-action", true)->setChecked(true);
    add_menu_action(view_menu, "Source Toolbar", "view-source-toolbar-action", true)->setChecked(true);
    add_menu_action(view_menu, "Source Icons", "view-source-icons-action", true)->setChecked(true);
    add_menu_action(view_menu, "Status Bar", "view-status-bar-action", true)->setChecked(true);
    add_menu_action(view_menu, "Stats", "view-stats-action");
    add_menu_action(view_menu, "Open Multiview", "view-multiview-action");
    add_menu_action(view_menu, "Always On Top", "view-always-on-top-action", true);

    auto* docks_menu = menuBar()->addMenu("&Docks");
    docks_menu->setObjectName("docks-menu");
    add_menu_action(docks_menu, "Lock Docks", "docks-lock-action", true);
    add_menu_action(docks_menu, "Full-Height Docks", "docks-full-height-action", true)->setChecked(true);
    docks_menu->addSeparator();
    add_menu_action(docks_menu, "Reset Docks", "docks-reset-action");
    add_menu_action(docks_menu, "Custom Browser Docks", "docks-browser-action");

    auto* profile_menu = menuBar()->addMenu("&Profile");
    profile_menu->setObjectName("profile-menu");
    add_menu_action(profile_menu, "New...", "profile-new-action");
    add_menu_action(profile_menu, "Duplicate...", "profile-duplicate-action");
    add_menu_action(profile_menu, "Rename...", "profile-rename-action");
    add_menu_action(profile_menu, "Import...", "profile-import-action");
    add_menu_action(profile_menu, "Export...", "profile-export-action");

    auto* scene_collection_menu = menuBar()->addMenu("Scene &Collection");
    scene_collection_menu->setObjectName("scene-collection-menu");
    add_menu_action(scene_collection_menu, "New...", "scene-collection-new-action");
    add_menu_action(scene_collection_menu, "Duplicate...", "scene-collection-duplicate-action");
    add_menu_action(scene_collection_menu, "Rename...", "scene-collection-rename-action");
    add_menu_action(scene_collection_menu, "Remove", "scene-collection-remove-action");
    add_menu_action(scene_collection_menu, "Import...", "scene-collection-import-action");
    add_menu_action(scene_collection_menu, "Export...", "scene-collection-export-action");
    scene_collection_menu->addSeparator();
    add_menu_action(scene_collection_menu, "Untitled", "scene-collection-current-action", true)->setChecked(true);

    auto* tools_menu = menuBar()->addMenu("&Tools");
    tools_menu->setObjectName("tools-menu");
    add_menu_action(tools_menu, "Auto-Configuration Wizard", "tools-auto-config-action");
    add_menu_action(tools_menu, "Plugin Manager", "tools-plugin-manager-action");
    add_menu_action(tools_menu, "Captions (Experimental)", "tools-captions-action");
    add_menu_action(tools_menu, "Automatic Scene Switcher", "tools-scene-switcher-action");
    add_menu_action(tools_menu, "Output Timer", "tools-output-timer-action");
    add_menu_action(tools_menu, "Scripts", "tools-scripts-action");
    add_menu_action(tools_menu, "WebSocket Server Settings", "tools-websocket-action");

    auto* help_menu = menuBar()->addMenu("&Help");
    help_menu->setObjectName("help-menu");
    auto* check_for_updates_action = add_menu_action(help_menu, "Check for Updates...", "help-update-action");
    auto* auto_updates_action =
        add_menu_action(help_menu, "Enable Auto Update Checks", "help-auto-update-action", true);
    auto_updates_action->setChecked(app_settings().value("updates/auto_check", true).toBool());
    add_menu_action(help_menu, "About Silly Rabbit Music Player", "help-about-action");
    auto* update_manager = new QNetworkAccessManager(this);
    const auto check_updates = [this, update_manager](bool user_initiated) {
        QNetworkRequest request(QUrl(QString::fromLatin1(kUpdateFeedUrl)));
        request.setRawHeader("User-Agent",
                            QByteArray("Silly-Rabbit-Music-Player/") + QByteArray(kAppVersion));
        request.setRawHeader("Accept", "application/vnd.github+json");
        auto* reply = update_manager->get(request);
        QObject::connect(reply, &QNetworkReply::finished, this, [reply, update_manager, this, user_initiated]() {
            remember_update_check_time();
            if (reply->error() != QNetworkReply::NoError) {
                if (user_initiated) {
                    const auto message =
                        QString("Could not check for updates right now.\nError: %1").arg(reply->errorString());
                    QMessageBox::warning(this, "Update Check", message);
                }
                reply->deleteLater();
                return;
            }
            const auto payload = reply->readAll();
            const auto body = QJsonDocument::fromJson(payload);
            if (!body.isObject()) {
                if (user_initiated) {
                    QMessageBox::warning(this, "Update Check", "Could not parse the release metadata.");
                }
                reply->deleteLater();
                return;
            }
            const auto data = body.object();
            const auto remote_version = data.value("tag_name").toString();
            const auto release_url = data.value("html_url").toString();
            QString installer_url;
            QString installer_name;
            for (const auto& asset_value : data.value("assets").toArray()) {
                const auto asset = asset_value.toObject();
                const auto candidate_name = asset.value("name").toString();
                const auto candidate_url = asset.value("browser_download_url").toString();
                if (candidate_name.endsWith(".exe", Qt::CaseInsensitive)
                    && candidate_url.startsWith("https://github.com/")) {
                    installer_name = candidate_name;
                    installer_url = candidate_url;
                    break;
                }
            }
            const bool new_release = is_version_newer(remote_version, QString::fromLatin1(kAppVersion));
            if (new_release) {
                const auto release_link = release_url.isEmpty() ? QString::fromLatin1(kUpdateUrl) : release_url;
                const auto update_text = (installer_url.isEmpty()
                    ? QString("A newer version is available (%1). You are running %2.\n\n"
                              "Open the releases page now?")
                    : QString("A newer version is available (%1). You are running %2.\n\n"
                              "Download and run the official installer now?"))
                        .arg(remote_version, QString::fromLatin1(kAppVersion));
                const auto response = QMessageBox::information(
                    this, "Update Available", update_text, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (response == QMessageBox::Yes) {
                    if (installer_url.isEmpty()) {
                        QDesktopServices::openUrl(QUrl(release_link));
                    } else {
                        auto download_directory =
                            QStandardPaths::writableLocation(QStandardPaths::TempLocation);
                        if (download_directory.isEmpty()) {
                            download_directory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
                        }
                        const auto download_path = QDir(download_directory).filePath(
                            QFileInfo(installer_name).fileName());
                        auto* destination = new QSaveFile(download_path);
                        auto* download_reply = update_manager->get(QNetworkRequest(QUrl(installer_url)));
                        QObject::connect(download_reply, &QNetworkReply::readyRead, this,
                                         [download_reply, destination]() {
                                             destination->write(download_reply->readAll());
                                         });
                        QObject::connect(download_reply, &QNetworkReply::finished, this,
                                         [download_reply, destination, download_path, update_manager, this]() {
                                             destination->write(download_reply->readAll());
                                             const bool saved = download_reply->error() == QNetworkReply::NoError
                                                 && destination->commit();
                                             if (saved) {
                                                 QProcess::startDetached(download_path, {});
                                                 QTimer::singleShot(250, qApp, &QCoreApplication::quit);
                                             } else {
                                                 QMessageBox::warning(
                                                     this, "Update Download",
                                                     QString("The installer could not be downloaded.\nError: %1")
                                                         .arg(download_reply->errorString()));
                                             }
                                             destination->deleteLater();
                                             download_reply->deleteLater();
                                         });
                    }
                }
            } else if (user_initiated) {
                QMessageBox::information(this, "Update Check", "You are running the latest version.");
            }
            reply->deleteLater();
        });
    };
    auto* update_timer = new QTimer(this);
    update_timer->setInterval(kUpdateIntervalHours * 60 * 60 * 1000);
    QObject::connect(update_timer, &QTimer::timeout, this, [check_updates]() {
        const bool auto_check = app_settings().value("updates/auto_check", true).toBool();
        if (!auto_check) {
            return;
        }
        check_updates(false);
    });
    if (auto_updates_action->isChecked()) {
        update_timer->start();
        if (should_check_for_updates_now()) {
            QTimer::singleShot(1500, this, [check_updates]() {
                check_updates(false);
            });
        }
    }

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);

    auto* toolbar = new QHBoxLayout();
    auto* new_button = new QPushButton("New", central);
    auto* save_button = new QPushButton("Save", central);
    auto* record_button = new QPushButton("Record", central);
    auto* stream_button = new QPushButton("Stream", central);
    auto* medal_button = new QPushButton("Sign in to Medal", central);
    toolbar->addWidget(new_button);
    toolbar->addWidget(save_button);
    toolbar->addStretch();
    toolbar->addWidget(medal_button);
    toolbar->addWidget(record_button);
    toolbar->addWidget(stream_button);

    auto* scenes_panel = create_scene_panel(controller_, central);
    auto* sources_panel = create_source_panel(controller_, central);
    auto* connections_panel = create_connections_panel(controller_, central);
    auto* preview_panel = create_preview_widget(controller_, central);
    auto* audio_panel = create_audio_mixer_panel(controller_, central);
    auto* transition_panel = create_transition_panel(central);
    auto* diagnostics_panel = create_diagnostics_panel(central);

    // Music is the first tab; the recording/streaming studio is the second.
    auto* main_tabs = new QTabWidget(central);
    main_tabs->setObjectName("main-tabs");
    auto* music_panel = new MusicPanel(main_tabs);
    main_tabs->addTab(music_panel, tr("Music"));
    // Watch: YouTube, Twitch, Netflix and other sites. One thing plays at a time.
    auto* watch_panel = new WatchPanel(main_tabs);
    main_tabs->addTab(watch_panel, tr("Watch"));
    music_panel->on_started_playing = [watch_panel] { watch_panel->pause(); };
    watch_panel->on_started_playing = [music_panel] { music_panel->player()->pause(); };
    // The studio needs a lot of room, so it scrolls instead of forcing a huge window.
    auto* studio_scroll = new QScrollArea(main_tabs);
    studio_scroll->setObjectName("studio-scroll");
    studio_scroll->setWidgetResizable(true);
    studio_scroll->setFrameShape(QFrame::NoFrame);
    auto* studio_page = new QWidget(studio_scroll);
    studio_page->setObjectName("studio-page");
    auto* studio_layout = new QVBoxLayout(studio_page);
    studio_layout->setContentsMargins(0, 0, 0, 0);
    studio_layout->addLayout(toolbar);
    studio_scroll->setWidget(studio_page);
    main_tabs->addTab(studio_scroll, tr("Studio"));
    root->addWidget(main_tabs, 1);

    auto* body = new QSplitter(Qt::Horizontal, studio_page);
    body->setObjectName("main-content-splitter");
    body->setChildrenCollapsible(false);

    auto* left_container = new QWidget(body);
    auto* left = new QVBoxLayout(left_container);
    left->setContentsMargins(0, 0, 0, 0);
    left->addWidget(scenes_panel, 1);
    left->addWidget(sources_panel, 2);
    body->addWidget(left_container);
    body->addWidget(preview_panel);

    auto* right_container = new QWidget(body);
    auto* right = new QVBoxLayout(right_container);
    right->setContentsMargins(0, 0, 0, 0);
    right->addWidget(connections_panel, 2);
    right->addWidget(create_profile_panel(controller_, central));
    right->addWidget(create_hotkey_panel(central));
    right->addWidget(create_controls_panel(controller_, central), 2);
    body->addWidget(right_container);
    body->setStretchFactor(0, 1);
    body->setStretchFactor(1, 4);
    body->setStretchFactor(2, 2);
    studio_layout->addWidget(body, 1);

    auto* bottom = new QSplitter(Qt::Horizontal, studio_page);
    bottom->setObjectName("bottom-dock-splitter");
    bottom->setChildrenCollapsible(false);
    bottom->addWidget(audio_panel);
    bottom->addWidget(transition_panel);
    bottom->addWidget(diagnostics_panel);
    bottom->setStretchFactor(0, 3);
    bottom->setStretchFactor(1, 2);
    bottom->setStretchFactor(2, 2);
    studio_layout->addWidget(bottom);
    auto* status_panel = create_status_strip(controller_, central);
    status_label_ = status_panel->findChild<QLabel*>("status-panel-label");
    if (status_label_ != nullptr) {
        status_label_->setSizePolicy(QSizePolicy::Ignored, status_label_->sizePolicy().verticalPolicy());
        status_label_->setMinimumWidth(40);
    }
    root->addWidget(status_panel);
    setCentralWidget(central);

    auto* scene_toggle = add_menu_action(docks_menu, "Scenes", "docks-scenes-action", true);
    scene_toggle->setChecked(true);
    QObject::connect(scene_toggle, &QAction::toggled, scenes_panel, &QWidget::setVisible);
    auto* source_toggle = add_menu_action(docks_menu, "Sources", "docks-sources-action", true);
    source_toggle->setChecked(true);
    QObject::connect(source_toggle, &QAction::toggled, sources_panel, &QWidget::setVisible);
    auto* audio_toggle = add_menu_action(docks_menu, "Audio Mixer", "docks-audio-action", true);
    audio_toggle->setChecked(true);
    QObject::connect(audio_toggle, &QAction::toggled, audio_panel, &QWidget::setVisible);
    auto* transition_toggle = add_menu_action(docks_menu, "Scene Transitions", "docks-transitions-action", true);
    transition_toggle->setChecked(true);
    QObject::connect(transition_toggle, &QAction::toggled, transition_panel, &QWidget::setVisible);
    auto* controls_toggle = add_menu_action(docks_menu, "Controls", "docks-controls-action", true);
    controls_toggle->setChecked(true);

    QObject::connect(new_action, &QAction::triggered, new_button, &QPushButton::click);
    QObject::connect(save_action, &QAction::triggered, save_button, &QPushButton::click);

    connect(new_button, &QPushButton::clicked, this, [this]() {
        controller_.new_project();
        refresh_status();
    });
    connect(save_button, &QPushButton::clicked, this, [this]() {
        controller_.save_project();
        refresh_status();
    });
    connect(record_button, &QPushButton::clicked, this, [this]() {
        if (controller_.recording_state() == RecordingState::Running) {
            controller_.stop_recording();
        } else {
            controller_.start_recording();
        }
        refresh_status();
    });
    connect(stream_button, &QPushButton::clicked, this, [this]() {
        if (controller_.streaming()) {
            controller_.stop_stream(OutputId{1});
        } else {
            controller_.start_stream(OutputId{1});
        }
        refresh_status();
    });
    QObject::connect(
        check_for_updates_action, &QAction::triggered, this, [check_updates]() {
            check_updates(true);
        });
    QObject::connect(
        auto_updates_action, &QAction::toggled, this, [update_timer, check_updates](bool enabled) {
            auto settings = app_settings();
            settings.setValue("updates/auto_check", enabled);
            if (!enabled) {
                update_timer->stop();
                return;
            }
            check_updates(true);
            update_timer->start();
        });
    connect(medal_button, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(QString::fromStdString(MedalBridge::sign_in_url())));
    });
    auto* refresh_timer = new QTimer(this);
    connect(refresh_timer, &QTimer::timeout, this, [this]() { refresh_status(); });
    refresh_timer->start(250);
    refresh_status();
}

void StudioWindow::refresh_status() {
    if (status_label_ == nullptr) {
        return;
    }
    const auto state = controller_.recording_state();
    const auto recording = state == RecordingState::Running   ? "recording"
                            : state == RecordingState::Starting ? "starting"
                            : state == RecordingState::Stopping ? "stopping"
                            : state == RecordingState::Failed   ? "failed"
                                                                : "idle";
    const auto streaming = controller_.streaming() ? "streaming" : "not streaming";
    const auto error = QString::fromStdString(controller_.recording_error());
    const auto stream_error = QString::fromStdString(controller_.stream_error());
    const auto detail = error.isEmpty() ? QString{} : QString("\nRecording error: %1").arg(error);
    const auto stream_detail = stream_error.isEmpty() ? QString{} : QString("\nStream error: %1").arg(stream_error);
    status_label_->setText(QString("Status: %1 / %2\nOutput: %3%4%5")
                               .arg(recording, streaming,
                                    QString::fromStdString(controller_.recording_output_path().generic_string()),
                                    detail, stream_detail));
}

}  // namespace rabbitstudio
