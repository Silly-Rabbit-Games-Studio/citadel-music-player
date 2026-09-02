#include <gtest/gtest.h>

#include <QApplication>
#include <QByteArray>
#include <QLabel>
#include <QPushButton>

#include "rabbitstudio/ui/studio_controller.hpp"
#include "rabbitstudio/ui/studio_window.hpp"

namespace rabbitstudio {

TEST(ProjectUiSmoke, WindowExposesTheFiveStudioAreas) {
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("windows"));
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    EXPECT_NE(window.findChild<QLabel*>("scene-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("preview-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("source-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("audio-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("status-panel-label"), nullptr);
}

TEST(ProjectUiSmoke, WindowOffersMedalBrowserSignIn) {
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("windows"));
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    bool found_medal_button = false;
    for (const auto* button : window.findChildren<QPushButton*>()) {
        found_medal_button = found_medal_button || button->text() == "Sign in to Medal";
    }
    EXPECT_TRUE(found_medal_button);
}

}  // namespace rabbitstudio
