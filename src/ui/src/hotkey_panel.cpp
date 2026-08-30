#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_hotkey_panel(QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    layout->addWidget(new QLabel("Hotkeys", panel));
    layout->addWidget(new QLabel("Record: Ctrl+Shift+R", panel));
    layout->addWidget(new QLabel("Stream: Ctrl+Shift+S", panel));
    return panel;
}

}  // namespace rabbitstudio
