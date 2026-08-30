#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_scene_panel(StudioController& controller, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Scenes", panel);
    title->setObjectName("scene-panel-label");
    layout->addWidget(title);
    for (const auto& scene : controller.project().scenes) {
        layout->addWidget(new QLabel(QString::fromStdString(scene.name), panel));
    }
    layout->addStretch();
    return panel;
}

}  // namespace rabbitstudio
