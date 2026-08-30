#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_source_panel(StudioController&, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Sources", panel);
    title->setObjectName("source-panel-label");
    layout->addWidget(title);
    layout->addWidget(new QLabel("Display / game capture", panel));
    layout->addWidget(new QLabel("Camera", panel));
    layout->addWidget(new QLabel("Microphone", panel));
    layout->addStretch();
    return panel;
}

}  // namespace rabbitstudio
