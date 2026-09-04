#pragma once

#include <QMainWindow>
#include <QLabel>

#include "rabbitstudio/ui/studio_controller.hpp"

namespace rabbitstudio {

QWidget* create_scene_panel(StudioController& controller, QWidget* parent);
QWidget* create_source_panel(StudioController& controller, QWidget* parent);
QWidget* create_connections_panel(StudioController& controller, QWidget* parent);
QWidget* create_preview_widget(StudioController& controller, QWidget* parent);
QWidget* create_audio_mixer_panel(StudioController& controller, QWidget* parent);
QWidget* create_status_strip(StudioController& controller, QWidget* parent);
QWidget* create_profile_panel(StudioController& controller, QWidget* parent);
QWidget* create_hotkey_panel(QWidget* parent);
QWidget* create_diagnostics_panel(QWidget* parent);

class StudioWindow final : public QMainWindow {
public:
    explicit StudioWindow(StudioController& controller, QWidget* parent = nullptr);

private:
    void refresh_status();

    StudioController& controller_;
    ::QLabel* status_label_{nullptr};
};

}  // namespace rabbitstudio
