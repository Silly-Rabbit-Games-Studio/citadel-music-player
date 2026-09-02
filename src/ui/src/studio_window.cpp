#include "rabbitstudio/ui/studio_window.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QDesktopServices>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include "rabbitstudio/platforms/medal_bridge.hpp"

namespace rabbitstudio {

StudioWindow::StudioWindow(StudioController& controller, QWidget* parent)
    : QMainWindow(parent), controller_(controller) {
    setObjectName("studio-window");
    setWindowTitle("Silly Rabbit Studio");
    resize(1100, 700);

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

    auto* body = new QHBoxLayout();
    body->addWidget(create_scene_panel(controller_, central), 1);
    body->addWidget(create_preview_widget(controller_, central), 4);
    auto* right = new QVBoxLayout();
    right->addWidget(create_source_panel(controller_, central));
    right->addWidget(create_audio_mixer_panel(controller_, central));
    right->addWidget(create_profile_panel(controller_, central));
    right->addWidget(create_hotkey_panel(central));
    body->addLayout(right, 2);
    root->addLayout(body, 1);

    root->addWidget(create_diagnostics_panel(central));
    auto* status_panel = create_status_strip(controller_, central);
    status_label_ = status_panel->findChild<QLabel*>("status-panel-label");
    root->addWidget(status_panel);
    setCentralWidget(central);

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
    refresh_status();
}

void StudioWindow::refresh_status() {
    if (status_label_ == nullptr) {
        return;
    }
    const auto recording = controller_.recording_state() == RecordingState::Running ? "recording" : "idle";
    const auto streaming = controller_.streaming() ? "streaming" : "not streaming";
    status_label_->setText(QString("Status: %1 / %2").arg(recording, streaming));
}

}  // namespace rabbitstudio
