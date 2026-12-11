#include <charconv>
#include <filesystem>
#include <string_view>

#include <QApplication>
#include <QDebug>
#include <QTimer>

#include "rabbitstudio/ui/studio_controller.hpp"
#include "rabbitstudio/ui/studio_window.hpp"

namespace {

int quit_after_ms(int argc, char** argv) {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) != "--quit-after-ms") {
            continue;
        }

        int milliseconds = 0;
        const auto text = std::string_view(argv[index + 1]);
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), milliseconds);
        if (error == std::errc{} && end == text.data() + text.size() && milliseconds >= 0) {
            return milliseconds;
        }
    }
    return -1;
}

bool is_headless(int argc, char** argv) {
    for (int index = 1; index < argc; ++index) {
        if (std::string_view(argv[index]) == "--headless") {
            return true;
        }
    }
    return false;
}

std::filesystem::path project_path(int argc, char** argv) {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) == "--project") {
            return std::filesystem::path(argv[index + 1]);
        }
    }
    return {};
}

}  // namespace

int main(int argc, char** argv) {
    Q_INIT_RESOURCE(rabbitstudio_ui);
    QApplication application(argc, argv);
    rabbitstudio::StudioController controller;
    if (!controller.new_project().has_value()) {
        qWarning() << "Unable to create a new project";
        return 1;
    }

    const auto selected_project = project_path(argc, argv);
    if (!selected_project.empty()) {
        const auto result = controller.open_project(selected_project);
        if (!result.has_value()) {
            qWarning().noquote() << QString::fromStdString(result.error().message);
            return 2;
        }
    }

    rabbitstudio::StudioWindow window(controller);

    if (!is_headless(argc, argv)) {
        window.show();
    }

    const int timeout = quit_after_ms(argc, argv);
    if (timeout >= 0) {
        QTimer::singleShot(timeout, &application, &QCoreApplication::quit);
    }

    return application.exec();
}
