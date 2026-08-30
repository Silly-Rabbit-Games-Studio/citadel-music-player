#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_audio_mixer_panel(StudioController&, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Audio Mixer", panel);
    title->setObjectName("audio-panel-label");
    layout->addWidget(title);
    layout->addWidget(new QLabel("Microphone     muted / gain", panel));
    layout->addWidget(new QLabel("Desktop audio  muted / gain", panel));
    layout->addStretch();
    return panel;
}

}  // namespace rabbitstudio
