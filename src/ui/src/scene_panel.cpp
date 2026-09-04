#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

QWidget* create_scene_panel(StudioController& controller, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Scenes", panel);
    title->setObjectName("scene-panel-label");
    layout->addWidget(title);
    auto* scene_list = new QListWidget(panel);
    scene_list->setObjectName("scene-list");
    for (const auto& scene : controller.project().scenes) {
        auto* item = new QListWidgetItem(QString::fromStdString(scene.name), scene_list);
        item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(scene.id.value()));
    }
    for (int index = 0; index < scene_list->count(); ++index) {
        if (scene_list->item(index)->data(Qt::UserRole).toULongLong() == controller.active_scene().value()) {
            scene_list->setCurrentRow(index);
            break;
        }
    }
    layout->addWidget(scene_list, 1);
    QObject::connect(scene_list, &QListWidget::currentItemChanged, panel,
                     [&controller](QListWidgetItem* current) {
                         if (current == nullptr) return;
                         (void)controller.activate_scene(SceneId{current->data(Qt::UserRole).toULongLong()});
                     });

    auto* buttons = new QHBoxLayout();
    auto* add_scene = new QPushButton("+ Add Scene", panel);
    add_scene->setObjectName("add-scene-button");
    buttons->addWidget(add_scene);
    buttons->addStretch();
    layout->addLayout(buttons);
    QObject::connect(add_scene, &QPushButton::clicked, panel, [&controller, scene_list, panel]() {
        bool accepted = false;
        const auto name = QInputDialog::getText(panel, "Add Scene", "Scene name:",
                                                QLineEdit::Normal, "New Scene", &accepted).trimmed();
        if (!accepted || name.isEmpty()) return;
        const auto added = controller.add_scene(name.toStdString());
        if (!added.has_value()) return;
        auto* item = new QListWidgetItem(name, scene_list);
        item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(added.value().value()));
        scene_list->setCurrentItem(item);
    });
    return panel;
}

}  // namespace rabbitstudio
