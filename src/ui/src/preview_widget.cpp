#include "rabbitstudio/ui/studio_window.hpp"

#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>

namespace rabbitstudio {

QWidget* create_preview_widget(StudioController&, QWidget* parent) {
    auto* panel = new QFrame(parent);
    panel->setFrameShape(QFrame::StyledPanel);
    panel->setStyleSheet("QFrame { background: #151922; color: #d8dee9; }");
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("GPU Preview", panel);
    title->setObjectName("preview-panel-label");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    auto* description = new QLabel("Primary display capture starts when Record is pressed.", panel);
    description->setAlignment(Qt::AlignCenter);
    layout->addWidget(description);
    return panel;
}

}  // namespace rabbitstudio
