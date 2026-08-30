#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_diagnostics_panel(QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    layout->addWidget(new QLabel("Diagnostics", panel));
    layout->addWidget(new QLabel("Preview adapts when CPU is busy", panel));
    layout->addWidget(new QLabel("Queues are bounded; dropped frames are reported", panel));
    return panel;
}

}  // namespace rabbitstudio
