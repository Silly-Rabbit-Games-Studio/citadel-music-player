#include "rabbitstudio/ui/studio_window.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif

namespace rabbitstudio {
namespace {

void populate_running_windows(QComboBox* picker) {
    picker->addItem("Select a running program...", QVariant::fromValue<qulonglong>(0));
#if defined(_WIN32)
    EnumWindows([](HWND window, LPARAM parameter) -> BOOL {
        if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr) return TRUE;
        const auto length = GetWindowTextLengthW(window);
        if (length <= 0) return TRUE;
        std::wstring title(static_cast<std::size_t>(length) + 1u, L'\0');
        const auto copied = GetWindowTextW(window, title.data(), static_cast<int>(title.size()));
        if (copied <= 0) return TRUE;
        title.resize(static_cast<std::size_t>(copied));
        auto* combo = reinterpret_cast<QComboBox*>(parameter);
        combo->addItem(QString::fromStdWString(title),
                       QVariant::fromValue<qulonglong>(reinterpret_cast<std::uintptr_t>(window)));
        return TRUE;
    }, reinterpret_cast<LPARAM>(picker));
#else
    picker->addItem("Native window discovery is unavailable on this platform", QVariant::fromValue<qulonglong>(0));
#endif
}

QWidget* create_source_page(const QString& source_type, QWidget* parent) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    auto* title = new QLabel(source_type, page);
    title->setStyleSheet("font-size: 16px; font-weight: 600;");
    layout->addWidget(title);

    if (source_type == "Game Capture" || source_type == "Window Capture") {
        layout->addWidget(new QLabel("Choose a running program to capture. Start the game first if it is not listed.", page));
        auto* picker = new QComboBox(page);
        picker->setObjectName("game-window-picker");
        populate_running_windows(picker);
        layout->addWidget(picker);
        auto* mode = new QComboBox(page);
        mode->setObjectName("game-capture-mode");
        mode->addItems({"Capture specific window", "Capture any fullscreen application",
                        "Capture foreground window with hotkey"});
        layout->addWidget(mode);
        auto* capture_audio = new QCheckBox("Capture audio (experimental)", page);
        auto* capture_cursor = new QCheckBox("Capture cursor", page);
        capture_cursor->setChecked(true);
        auto* capture_overlay = new QCheckBox("Capture third-party overlays (such as Steam)", page);
        layout->addWidget(capture_audio);
        layout->addWidget(capture_cursor);
        layout->addWidget(capture_overlay);
    } else if (source_type == "Display Capture") {
        layout->addWidget(new QLabel("Captures the selected display through the platform GPU path.", page));
        auto* display = new QComboBox(page);
        display->addItem("Primary display");
        layout->addWidget(display);
    } else if (source_type == "Audio Input Capture" || source_type == "Audio Output Capture" ||
               source_type == "Video Capture Device") {
        layout->addWidget(new QLabel("Device selection will be connected to the native audio/camera backend.", page));
        auto* device = new QComboBox(page);
        device->addItem("Default device");
        device->addItem("Disabled");
        layout->addWidget(device);
    } else {
        layout->addWidget(new QLabel("Add this source to the current scene.", page));
    }

    layout->addStretch();
    return page;
}

QDialog* create_add_source_dialog(StudioController& controller, QListWidget* source_list, QWidget* parent) {
    auto* dialog = new QDialog(parent);
    dialog->setObjectName("add-source-dialog");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Add Source");
    dialog->resize(760, 520);

    auto* root = new QVBoxLayout(dialog);
    auto* content = new QHBoxLayout();
    auto* source_types = new QListWidget(dialog);
    source_types->setObjectName("source-type-list");
    source_types->addItems({"Recently Created", "Application Audio Capture (Beta)", "Audio Input Capture",
                            "Audio Output Capture", "Browser", "Color", "Display Capture", "Game Capture",
                            "Image", "Image Slide Show", "Media", "Scene", "Text", "Video Capture Device",
                            "Window Capture"});
    source_types->setCurrentRow(0);
    content->addWidget(source_types, 1);

    auto* pages = new QStackedWidget(dialog);
    pages->setObjectName("source-type-pages");
    for (int index = 0; index < source_types->count(); ++index) {
        pages->addWidget(create_source_page(source_types->item(index)->text(), pages));
    }
    QObject::connect(source_types, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);
    content->addWidget(pages, 3);
    root->addLayout(content, 1);

    auto* visible = new QCheckBox("Make source visible", dialog);
    visible->setChecked(true);
    root->addWidget(visible);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    auto* add = buttons->addButton("Add Source", QDialogButtonBox::AcceptRole);
    add->setObjectName("add-source-confirm-button");
    QObject::connect(add, &QPushButton::clicked, dialog, [&controller, source_types, source_list, pages, dialog]() {
        const auto* item = source_types->currentItem();
        if (item == nullptr || item->text() == "Recently Created") {
            return;
        }
        if (item->text() == "Display Capture") {
            if (!controller.set_capture_target(CaptureTargetKind::PrimaryDisplay, 0).has_value()) return;
        } else if (item->text() == "Game Capture" || item->text() == "Window Capture") {
            auto* picker = pages->currentWidget()->findChild<QComboBox*>("game-window-picker");
            auto* mode = pages->currentWidget()->findChild<QComboBox*>("game-capture-mode");
            if (picker == nullptr || mode == nullptr) return;
            const auto native_id = picker->currentData().toULongLong();
            const auto target_kind = mode->currentIndex() == 0
                                         ? CaptureTargetKind::Window
                                         : CaptureTargetKind::ForegroundWindow;
            if (target_kind == CaptureTargetKind::Window && native_id == 0) return;
            if (!controller.set_capture_target(target_kind, native_id).has_value()) return;
        }
        source_list->addItem(item->text());
        dialog->close();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    root->addWidget(buttons);
    return dialog;
}

}  // namespace

QWidget* create_source_panel(StudioController& controller, QWidget* parent) {
    auto* panel = new QGroupBox("Sources", parent);
    panel->setObjectName("sources-panel");
    auto* layout = new QVBoxLayout(panel);
    auto* title = new QLabel("Sources", panel);
    title->setObjectName("source-panel-label");
    layout->addWidget(title);

    auto* source_list = new QListWidget(panel);
    source_list->setObjectName("source-list");
    source_list->addItem("No sources yet — add one below");
    source_list->item(0)->setFlags(Qt::NoItemFlags);
    layout->addWidget(source_list, 1);

    auto* toolbar = new QHBoxLayout();
    auto* add = new QPushButton("+ Add Source", panel);
    add->setObjectName("add-source-button");
    auto* properties = new QPushButton("Properties", panel);
    properties->setObjectName("source-properties-button");
    toolbar->addWidget(add);
    toolbar->addWidget(properties);
    layout->addLayout(toolbar);

    QObject::connect(add, &QPushButton::clicked, panel, [&controller, source_list, panel]() {
        auto* dialog = create_add_source_dialog(controller, source_list, panel);
        dialog->show();
    });
    QObject::connect(properties, &QPushButton::clicked, panel, [&controller, source_list, panel]() {
        const auto* selected = source_list->currentItem();
        if (selected == nullptr || selected->flags() == Qt::NoItemFlags) {
            return;
        }
        auto* dialog = create_add_source_dialog(controller, source_list, panel);
        dialog->setWindowTitle("Properties: " + selected->text());
        dialog->show();
    });
    return panel;
}

}  // namespace rabbitstudio
