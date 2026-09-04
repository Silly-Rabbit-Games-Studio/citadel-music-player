#include "rabbitstudio/ui/studio_window.hpp"

#include <filesystem>

#include <QHBoxLayout>
#include <QLabel>
#include <QDesktopServices>
#include <QDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QMenu>
#include <QMenuBar>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStringList>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include "rabbitstudio/platforms/medal_bridge.hpp"
#include "rabbitstudio/audio/device_discovery.hpp"

namespace rabbitstudio {
namespace {

QAction* add_menu_action(QMenu* menu, const QString& text, const char* object_name, bool checkable = false) {
    auto* action = menu->addAction(text);
    action->setObjectName(object_name);
    action->setCheckable(checkable);
    return action;
}

QSettings app_settings() {
    return QSettings(QStringLiteral("Rabbit Studios"), QStringLiteral("Rabbit Studios Video Player"));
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
        dialog->setWindowTitle("Rabbit Studios Video Player Settings");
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
                                         recording_folder, "Choose the Rabbit Studios Video Player recording folder",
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
    setObjectName("studio-window");
    setWindowTitle("Rabbit Studios Video Player");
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
    add_menu_action(help_menu, "About Rabbit Studios Video Player", "help-about-action");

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
    root->addLayout(toolbar);

    auto* scenes_panel = create_scene_panel(controller_, central);
    auto* sources_panel = create_source_panel(controller_, central);
    auto* connections_panel = create_connections_panel(controller_, central);
    auto* preview_panel = create_preview_widget(controller_, central);
    auto* audio_panel = create_audio_mixer_panel(controller_, central);
    auto* transition_panel = create_transition_panel(central);
    auto* diagnostics_panel = create_diagnostics_panel(central);

    auto* body = new QHBoxLayout();
    auto* left = new QVBoxLayout();
    left->addWidget(scenes_panel, 1);
    left->addWidget(sources_panel, 2);
    body->addLayout(left, 1);
    body->addWidget(preview_panel, 4);
    auto* right = new QVBoxLayout();
    right->addWidget(connections_panel, 2);
    right->addWidget(create_profile_panel(controller_, central));
    right->addWidget(create_hotkey_panel(central));
    right->addWidget(create_controls_panel(controller_, central), 2);
    body->addLayout(right, 2);
    root->addLayout(body, 1);

    auto* bottom = new QHBoxLayout();
    bottom->addWidget(audio_panel, 3);
    bottom->addWidget(transition_panel, 2);
    bottom->addWidget(diagnostics_panel, 2);
    root->addLayout(bottom);
    auto* status_panel = create_status_strip(controller_, central);
    status_label_ = status_panel->findChild<QLabel*>("status-panel-label");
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
