#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_status_strip(StudioController&, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Status", panel);
    title->setObjectName("status-panel-label");
    layout->addWidget(title);
    layout->addWidget(new QLabel("CPU: waiting for capture    RAM: waiting for capture", panel));
    return panel;
}

}  // namespace rabbitstudio
