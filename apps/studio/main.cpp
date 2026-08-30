#include <charconv>
#include <string_view>

#include <QApplication>
#include <QMainWindow>
#include <QTimer>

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

}  // namespace

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QMainWindow window;

    if (!is_headless(argc, argv)) {
        window.setWindowTitle("Silly Rabbit Studio");
        window.resize(960, 540);
        window.show();
    }

    const int timeout = quit_after_ms(argc, argv);
    if (timeout >= 0) {
        QTimer::singleShot(timeout, &application, &QCoreApplication::quit);
    }

    return application.exec();
}
