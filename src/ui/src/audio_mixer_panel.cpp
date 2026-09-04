#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_audio_mixer_panel(StudioController& controller, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Audio Mixer", panel);
    title->setObjectName("audio-panel-label");
    layout->addWidget(title);
    const auto add_channel = [panel, layout, &controller](const QString& name,
                                                          const char* slider_name,
                                                          const char* mute_name,
                                                          bool microphone) {
        auto* row = new QHBoxLayout();
        auto* label = new QLabel(name, panel);
        label->setMinimumWidth(100);
        auto* volume = new QSlider(Qt::Horizontal, panel);
        volume->setObjectName(slider_name);
        volume->setRange(0, 200);
        volume->setValue(100);
        volume->setToolTip("Volume: 100%");
        auto* value = new QLabel("100%", panel);
        value->setMinimumWidth(42);
        auto* mute = new QCheckBox("Mute", panel);
        mute->setObjectName(mute_name);
        mute->setChecked(false);
        row->addWidget(label);
        row->addWidget(volume, 1);
        row->addWidget(value);
        row->addWidget(mute);
        layout->addLayout(row);
        const auto apply = [volume, mute, value, microphone, &controller]() {
            const auto percent = volume->value();
            value->setText(QString::number(percent) + "%");
            volume->setToolTip("Volume: " + QString::number(percent) + "%");
            const auto gain = static_cast<float>(percent) / 100.0F;
            if (microphone) {
                (void)controller.set_microphone_audio_mix(gain, mute->isChecked());
            } else {
                (void)controller.set_desktop_audio_mix(gain, mute->isChecked());
            }
        };
        QObject::connect(volume, &QSlider::valueChanged, panel, [apply](int) { apply(); });
        QObject::connect(mute, &QCheckBox::toggled, panel, [apply](bool) { apply(); });
    };
    add_channel("Desktop Audio", "desktop-audio-volume", "desktop-audio-mute", false);
    add_channel("Microphone", "microphone-volume", "microphone-mute", true);
    layout->addStretch();
    return panel;
}

}  // namespace rabbitstudio
