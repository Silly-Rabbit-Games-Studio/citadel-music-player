#include <gtest/gtest.h>

#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QAction>
#include <QByteArray>
#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QSlider>
#include <QSplitter>
#include <QSettings>
#include <QScrollArea>
#include <QTabWidget>

#include "rabbitstudio/ui/studio_controller.hpp"
#include "rabbitstudio/ui/studio_window.hpp"
#include "rabbitstudio/ui/music_panel.hpp"
#include "rabbitstudio/ui/web_surface.hpp"
#include "rabbitstudio/ui/watch_panel.hpp"
#include "rabbitstudio/ui/spectrum_widget.hpp"

#include <QTemporaryDir>

// Q_INIT_RESOURCE must be used outside any namespace.
static void init_test_resources() { Q_INIT_RESOURCE(rabbitstudio_ui); }

// The UI tests run invisibly (offscreen) so they never put windows or error boxes
// on the desktop. Set RABBITSTUDIO_UI_NATIVE_TESTS=1 to run them on the real
// desktop, which the native window-capture test needs.
static bool native_ui_tests() {
    return qEnvironmentVariableIntValue("RABBITSTUDIO_UI_NATIVE_TESTS") == 1;
}

static void use_default_test_platform() {
    qputenv("QT_QPA_PLATFORM", native_ui_tests() ? QByteArrayLiteral("windows") : QByteArrayLiteral("offscreen"));
    // Qt problems go to the test log, never to a message box.
    qputenv("QT_FORCE_STDERR_LOGGING", QByteArrayLiteral("1"));
#if defined(Q_OS_LINUX)
    // Build machines often lack GStreamer plugins; Qt's FFmpeg backend always works.
    if (qEnvironmentVariableIsEmpty("QT_MEDIA_BACKEND")) qputenv("QT_MEDIA_BACKEND", QByteArrayLiteral("ffmpeg"));
#endif
}

namespace rabbitstudio {

TEST(ProjectUiSmoke, WindowExposesTheFiveStudioAreas) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    init_test_resources();
    EXPECT_TRUE(QFile::exists(QStringLiteral(":/rabbitstudio/icons/rabbit-studio.ico")));
    EXPECT_FALSE(QIcon(QStringLiteral(":/rabbitstudio/icons/rabbit-studio.ico")).isNull());
    QSettings(QStringLiteral("Silly Rabbit Games Studio"), QStringLiteral("Silly Rabbit Music Player")).clear();
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    EXPECT_EQ(window.windowTitle(), QStringLiteral("Silly Rabbit Music Player"));
    EXPECT_FALSE(window.windowIcon().isNull());
    const auto* auto_updates = window.findChild<QAction*>("help-auto-update-action");
    ASSERT_NE(auto_updates, nullptr);
    EXPECT_TRUE(auto_updates->isChecked());

    EXPECT_NE(window.findChild<QLabel*>("scene-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("preview-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("source-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("audio-panel-label"), nullptr);
    EXPECT_NE(window.findChild<QLabel*>("status-panel-label"), nullptr);
}

TEST(ProjectUiSmoke, MusicTabComesFirstWithPlayerControls) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    init_test_resources();
    QSettings(QStringLiteral("Silly Rabbit Games Studio"), QStringLiteral("Silly Rabbit Music Player")).clear();
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    const auto* tabs = window.findChild<QTabWidget*>("main-tabs");
    ASSERT_NE(tabs, nullptr);
    ASSERT_EQ(tabs->count(), 3);
    EXPECT_EQ(tabs->tabText(0), QStringLiteral("Music"));
    EXPECT_EQ(tabs->tabText(1), QStringLiteral("Watch"));
    EXPECT_EQ(tabs->tabText(2), QStringLiteral("Studio"));
    EXPECT_EQ(tabs->currentIndex(), 0);
    EXPECT_NE(window.findChild<QSplitter*>("main-content-splitter"), nullptr);

    // MusicPanel has no Q_OBJECT, so look it up as a QWidget.
    auto* music = dynamic_cast<MusicPanel*>(window.findChild<QWidget*>("music-panel"));
    ASSERT_NE(music, nullptr);
    for (const char* name : {"music-play-button", "music-next-button", "music-previous-button", "music-stop-button",
                             "music-shuffle-button", "music-repeat-button", "music-add-button"}) {
        EXPECT_NE(music->findChild<QPushButton*>(name), nullptr) << name;
    }
    EXPECT_NE(music->findChild<QSlider*>("music-volume-slider"), nullptr);
    EXPECT_NE(music->findChild<QSlider*>("music-seek-slider"), nullptr);
    const auto* outputs = music->findChild<QComboBox*>("music-output-combo");
    ASSERT_NE(outputs, nullptr);
    EXPECT_EQ(outputs->itemText(0), QStringLiteral("System default"));

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("First Song.mp3"));
    const QString second = dir.filePath(QStringLiteral("Second Song.mp3"));
    EXPECT_EQ(music->add_files({first, second, first}), 2);
    const auto* list = music->findChild<QListWidget*>("music-track-list");
    ASSERT_NE(list, nullptr);
    ASSERT_EQ(list->count(), 2);
    EXPECT_EQ(list->item(0)->text(), QStringLiteral("1. First Song"));
    EXPECT_EQ(music->findChild<QLabel*>("music-now-playing")->text(), QStringLiteral("First Song"));

    // Clicking Next loads the second track without disturbing the queue.
    music->findChild<QPushButton*>("music-next-button")->click();
    EXPECT_EQ(music->playlist().index(), 1);
    EXPECT_EQ(music->findChild<QLabel*>("music-now-playing")->text(), QStringLiteral("Second Song"));

    // Repeat cycles off -> all -> one -> off.
    auto* repeat = music->findChild<QPushButton*>("music-repeat-button");
    repeat->click();
    EXPECT_EQ(repeat->text(), QStringLiteral("Repeat: all"));
    repeat->click();
    EXPECT_EQ(repeat->text(), QStringLiteral("Repeat: one"));
    repeat->click();
    EXPECT_EQ(repeat->text(), QStringLiteral("Repeat: off"));
}

TEST(ProjectUiSmoke, WindowCanShrinkToACompactPlayer) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    init_test_resources();
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);
    window.show();

    // A very long song title must not widen the window.
    auto* music = dynamic_cast<MusicPanel*>(window.findChild<QWidget*>("music-panel"));
    ASSERT_NE(music, nullptr);
    music->add_files({QStringLiteral("/music/") + QString(200, QLatin1Char('x')) + QStringLiteral(".mp3")});

    const QSize minimum = window.minimumSizeHint();
    EXPECT_LE(minimum.width(), 480);
    EXPECT_LE(minimum.height(), 460);
    window.resize(480, 460);
    EXPECT_LE(window.width(), 480);
    EXPECT_LE(window.height(), 460);
    EXPECT_NE(window.findChild<QScrollArea*>("studio-scroll"), nullptr);
}

TEST(WebAddress, TypedTextBecomesAnHttpsAddressOrAYouTubeSearch) {
    EXPECT_TRUE(normalize_web_address(QStringLiteral("   ")).isEmpty());
    EXPECT_EQ(normalize_web_address(QStringLiteral("youtube.com")).toString(), QStringLiteral("https://youtube.com"));
    EXPECT_EQ(normalize_web_address(QStringLiteral("http://twitch.tv")).toString(), QStringLiteral("https://twitch.tv"));
    EXPECT_EQ(normalize_web_address(QStringLiteral("https://kick.com/x")).toString(), QStringLiteral("https://kick.com/x"));
    EXPECT_EQ(normalize_web_address(QStringLiteral("lofi beats")).toString(QUrl::FullyEncoded),
              QStringLiteral("https://www.youtube.com/results?search_query=lofi%20beats"));
    EXPECT_EQ(site_control_script(QStringLiteral("skip"), QStringLiteral("'next'")),
              QStringLiteral("(window.__citadelSite ? window.__citadelSite.skip('next') : null)"));
}

TEST(ProjectUiSmoke, WatchTabPlaysVideoWebsites) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    init_test_resources();
    QSettings(QStringLiteral("Silly Rabbit Games Studio"), QStringLiteral("Silly Rabbit Music Player")).clear();
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    const auto* tabs = window.findChild<QTabWidget*>("main-tabs");
    ASSERT_NE(tabs, nullptr);
    ASSERT_EQ(tabs->count(), 3);
    EXPECT_EQ(tabs->tabText(1), QStringLiteral("Watch"));

    auto* music = dynamic_cast<MusicPanel*>(window.findChild<QWidget*>("music-panel"));
    ASSERT_NE(music, nullptr);
    EXPECT_NE(music->findChild<QWidget*>("music-video-widget"), nullptr);
    EXPECT_TRUE(site_controls_source().contains(QStringLiteral("__citadelSite")));

    auto* watch = dynamic_cast<WatchPanel*>(window.findChild<QWidget*>("watch-panel"));
    ASSERT_NE(watch, nullptr);
    const auto* sites = watch->findChild<QComboBox*>("web-sites-combo");
    ASSERT_NE(sites, nullptr);
    for (const char* name : {"YouTube Music", "YouTube", "Twitch", "Netflix", "Crunchyroll", "Medal (game clips)"}) {
        EXPECT_GE(sites->findText(QString::fromUtf8(name)), 0) << name;
    }
    for (const char* name : {"watch-play-button", "watch-next-button", "watch-previous-button", "watch-repeat-button",
                             "watch-back-button", "watch-forward-button", "watch-mini-button", "watch-on-top-button"}) {
        EXPECT_NE(watch->findChild<QPushButton*>(name), nullptr) << name;
    }
    // Invisible test runs never start a real browser.
    EXPECT_NE(watch->findChild<QLabel*>("web-notice-label"), nullptr);

    watch->open(QStringLiteral("youtube.com"));
    EXPECT_EQ(watch->findChild<QLineEdit*>("web-address-edit")->text(), QStringLiteral("https://youtube.com"));
}

TEST(ProjectUiSmoke, MusicTabHasTheClassicDeckAndVisualizer) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    init_test_resources();
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);
    window.resize(720, 560);
    window.show();

    auto* spectrum = dynamic_cast<SpectrumWidget*>(window.findChild<QWidget*>("music-spectrum"));
    ASSERT_NE(spectrum, nullptr);
    ASSERT_EQ(spectrum->levels().size(), 20u);
    spectrum->set_levels(std::vector<float>(20, 0.75f));
    EXPECT_FLOAT_EQ(spectrum->levels()[3], 0.75f);
    spectrum->clear();
    EXPECT_FLOAT_EQ(spectrum->levels()[3], 0.0f);

    const auto* music = window.findChild<QWidget*>("music-panel");
    ASSERT_NE(music, nullptr);
    EXPECT_TRUE(music->styleSheet().contains(QStringLiteral("#00e640")));

    auto* panel = dynamic_cast<MusicPanel*>(const_cast<QWidget*>(music));
    ASSERT_NE(panel, nullptr);
    panel->set_mini(true);
    EXPECT_FALSE(panel->findChild<QWidget*>("music-library")->isVisible());
    EXPECT_LE(window.height(), 460);
    panel->set_mini(false);
    EXPECT_TRUE(panel->findChild<QWidget*>("music-library")->isVisible());
    EXPECT_EQ(window.size(), QSize(720, 560));

    if (const QByteArray shot = qgetenv("RABBITSTUDIO_UI_SCREENSHOT"); !shot.isEmpty()) {
        spectrum->set_levels({0.2f, 0.5f, 0.8f, 0.9f, 0.7f, 0.6f, 0.75f, 0.5f, 0.45f, 0.6f,
                              0.4f, 0.35f, 0.5f, 0.3f, 0.25f, 0.3f, 0.2f, 0.15f, 0.1f, 0.05f});
        window.grab().save(QString::fromLocal8Bit(shot));
        panel->set_mini(true);
        window.grab().save(QString::fromLocal8Bit(shot) + QStringLiteral(".mini.png"));
        panel->set_mini(false);
    }
}

TEST(ProjectUiSmoke, SceneAndMixerPanelsExposeEditableControls) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    auto* scenes = window.findChild<QListWidget*>("scene-list");
    ASSERT_NE(scenes, nullptr);
    EXPECT_EQ(scenes->count(), 4);
    EXPECT_NE(window.findChild<QPushButton*>("add-scene-button"), nullptr);
    EXPECT_NE(window.findChild<QSlider*>("desktop-audio-volume"), nullptr);
    EXPECT_NE(window.findChild<QCheckBox*>("desktop-audio-mute"), nullptr);
    EXPECT_NE(window.findChild<QSlider*>("microphone-volume"), nullptr);
    EXPECT_NE(window.findChild<QCheckBox*>("microphone-mute"), nullptr);

    scenes->setCurrentRow(2);
    QApplication::processEvents();
    EXPECT_EQ(controller.active_scene(), controller.project().scenes[2].id);
}

TEST(ProjectUiSmoke, StudioAreasCanBeResizedWithSplitters) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    const auto* main_splitter = window.findChild<QSplitter*>("main-content-splitter");
    const auto* bottom_splitter = window.findChild<QSplitter*>("bottom-dock-splitter");
    ASSERT_NE(main_splitter, nullptr);
    ASSERT_NE(bottom_splitter, nullptr);
    EXPECT_EQ(main_splitter->orientation(), Qt::Horizontal);
    EXPECT_EQ(bottom_splitter->orientation(), Qt::Horizontal);
    EXPECT_EQ(main_splitter->count(), 3);
    EXPECT_EQ(bottom_splitter->count(), 3);
}

TEST(ProjectUiSmoke, WindowOffersMedalBrowserSignIn) {
    use_default_test_platform();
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

TEST(ProjectUiSmoke, WindowOffersMedalClipAndImportControls) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    EXPECT_NE(window.findChild<QPushButton*>("medal-save-clip-button"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("medal-import-recording-button"), nullptr);
    EXPECT_NE(window.findChild<QLineEdit*>("medal-public-key-edit"), nullptr);
    EXPECT_NE(window.findChild<QLineEdit*>("medal-folder-edit"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("medal-folder-button"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("medal-create-folder-button"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("medal-open-folder-button"), nullptr);
    auto* send_to_medal = window.findChild<QPushButton*>("medal-import-recording-button");
    ASSERT_NE(send_to_medal, nullptr);
    EXPECT_EQ(send_to_medal->text(), "Send Clip to Medal");
    EXPECT_NE(window.findChild<QPushButton*>("youtube-upload-recording-button"), nullptr);
}

TEST(ProjectUiSmoke, WindowOffersProviderConnectionControls) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    EXPECT_NE(window.findChild<QWidget*>("connections-panel"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("connect-youtube"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("connect-twitch"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("connect-kick"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("connect-medal"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("configure-rtmp"), nullptr);
}

TEST(ProjectUiSmoke, WindowOffersOutputAndReplaySettings) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    EXPECT_NE(window.findChild<QPushButton*>("settings-button"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("replay-buffer-button"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("studio-mode-button"), nullptr);
}

TEST(ProjectUiSmoke, WindowOffersObsMenusAndSourceWorkflow) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    EXPECT_NE(window.findChild<QMenu*>("view-menu"), nullptr);
    EXPECT_NE(window.findChild<QMenu*>("docks-menu"), nullptr);
    EXPECT_NE(window.findChild<QMenu*>("scene-collection-menu"), nullptr);
    EXPECT_NE(window.findChild<QMenu*>("tools-menu"), nullptr);
    EXPECT_NE(window.findChild<QPushButton*>("add-source-button"), nullptr);
}

TEST(ProjectUiSmoke, AddSourceDialogOffersGameAndWindowCapture) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    auto* add_source = window.findChild<QPushButton*>("add-source-button");
    ASSERT_NE(add_source, nullptr);
    add_source->click();

    auto* dialog = window.findChild<QDialog*>("add-source-dialog");
    ASSERT_NE(dialog, nullptr);
    auto* source_types = dialog->findChild<QListWidget*>("source-type-list");
    ASSERT_NE(source_types, nullptr);
    EXPECT_NE(source_types->findItems("Game Capture", Qt::MatchExactly).size(), 0);
    EXPECT_NE(source_types->findItems("Window Capture", Qt::MatchExactly).size(), 0);
}

TEST(ProjectUiSmoke, ChoosingAWindowSourceSelectsARealNativeCaptureTarget) {
    if (!native_ui_tests()) {
        GTEST_SKIP() << "Needs a real desktop window; set RABBITSTUDIO_UI_NATIVE_TESTS=1";
    }
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    QWidget capture_window;
    capture_window.setWindowTitle("Rabbit Capture Test Window");
    capture_window.resize(320, 180);
    capture_window.show();
    QApplication::processEvents();

    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);
    window.findChild<QPushButton*>("add-source-button")->click();
    auto* dialog = window.findChild<QDialog*>("add-source-dialog");
    ASSERT_NE(dialog, nullptr);
    auto* source_types = dialog->findChild<QListWidget*>("source-type-list");
    auto* pages = dialog->findChild<QStackedWidget*>("source-type-pages");
    ASSERT_NE(source_types, nullptr);
    ASSERT_NE(pages, nullptr);
    source_types->setCurrentItem(source_types->findItems("Window Capture", Qt::MatchExactly).front());
    QApplication::processEvents();
    auto* picker = pages->currentWidget()->findChild<QComboBox*>("game-window-picker");
    ASSERT_NE(picker, nullptr);
    const auto window_index = picker->findText("Rabbit Capture Test Window", Qt::MatchContains);
    ASSERT_GE(window_index, 0);
    picker->setCurrentIndex(window_index);
    dialog->findChild<QPushButton*>("add-source-confirm-button")->click();

    EXPECT_EQ(controller.capture_target().kind, CaptureTargetKind::Window);
    EXPECT_NE(controller.capture_target().native_id, 0u);
}

TEST(ProjectUiSmoke, SettingsDialogOffersProviderAndRecordingControls) {
    use_default_test_platform();
    int argc = 1;
    char application_name[] = "rabbitstudio_ui_tests";
    char* argv[] = {application_name, nullptr};
    QApplication application(argc, argv);
    StudioController controller;
    ASSERT_TRUE(controller.new_project().has_value());
    StudioWindow window(controller);

    auto* settings = window.findChild<QPushButton*>("settings-button");
    ASSERT_NE(settings, nullptr);
    settings->click();

    auto* dialog = window.findChild<QDialog*>("settings-dialog");
    ASSERT_NE(dialog, nullptr);
    auto* service = dialog->findChild<QComboBox*>("stream-service-combo");
    ASSERT_NE(service, nullptr);
    EXPECT_NE(service->findText("YouTube Live"), -1);
    EXPECT_NE(service->findText("Twitch"), -1);
    EXPECT_NE(service->findText("Kick"), -1);
    EXPECT_NE(service->findText("Facebook Live"), -1);
    EXPECT_NE(service->findText("Rumble"), -1);
    EXPECT_NE(service->findText("TikTok Live"), -1);
    EXPECT_NE(service->findText("SOOP Korea"), -1);
    EXPECT_NE(service->findText("CHZZK"), -1);
    EXPECT_NE(service->findText("Bilibili Live"), -1);
    EXPECT_NE(service->findText("Picarto"), -1);
    EXPECT_GE(service->count(), 25);
    EXPECT_EQ(service->findText("DLive"), -1);
    EXPECT_EQ(service->findText("Trovo"), -1);
    EXPECT_EQ(service->findText("KakaoTV"), -1);
    EXPECT_EQ(service->findText("NaverTV"), -1);
    EXPECT_EQ(service->findText("Mixer"), -1);
    EXPECT_EQ(service->findText("V LIVE"), -1);
    EXPECT_EQ(service->findText("Caffeine"), -1);
    EXPECT_EQ(service->findText("Huajiao"), -1);
    EXPECT_EQ(service->findText("BLAST.tv"), -1);
    EXPECT_EQ(service->findText("FACEIT Watch"), -1);
    EXPECT_EQ(service->findText("SteamTV"), -1);
    EXPECT_EQ(service->findText("Longzhu"), -1);
    EXPECT_NE(dialog->findChild<QPushButton*>("connect-account-button"), nullptr);
    EXPECT_NE(dialog->findChild<QPushButton*>("use-stream-key-button"), nullptr);
    auto* stream_server = dialog->findChild<QLineEdit*>("stream-server-edit");
    ASSERT_NE(stream_server, nullptr);
    service->setCurrentText("Twitch");
    QApplication::processEvents();
    EXPECT_EQ(stream_server->text(), "rtmps://live.twitch.tv:443/app");
    service->setCurrentText("YouTube Live");
    QApplication::processEvents();
    EXPECT_EQ(stream_server->text(), "rtmps://a.rtmps.youtube.com/live2");
    service->setCurrentText("Facebook Live");
    QApplication::processEvents();
    EXPECT_EQ(stream_server->text(), "rtmps://live-api-s.facebook.com:443/rtmp");
    service->setCurrentText("Custom...");
    QApplication::processEvents();
    EXPECT_TRUE(stream_server->text().isEmpty());
    EXPECT_NE(dialog->findChild<QLineEdit*>("stream-key-edit"), nullptr);
    EXPECT_NE(dialog->findChild<QComboBox*>("recording-format-combo"), nullptr);
    EXPECT_NE(dialog->findChild<QComboBox*>("video-encoder-combo"), nullptr);
    EXPECT_NE(dialog->findChild<QLineEdit*>("recording-folder-edit"), nullptr);
    EXPECT_NE(dialog->findChild<QPushButton*>("recording-folder-button"), nullptr);
    auto* desktop_audio = dialog->findChild<QComboBox*>("desktop-audio-device-combo");
    auto* microphone = dialog->findChild<QComboBox*>("microphone-device-combo");
    ASSERT_NE(desktop_audio, nullptr);
    ASSERT_NE(microphone, nullptr);
    EXPECT_GT(desktop_audio->count(), 0);
    EXPECT_GT(microphone->count(), 0);
    auto* split_enabled = dialog->findChild<QCheckBox*>("recording-split-enabled");
    auto* split_hours = dialog->findChild<QSpinBox*>("recording-split-hours");
    ASSERT_NE(split_enabled, nullptr);
    ASSERT_NE(split_hours, nullptr);
    EXPECT_TRUE(split_enabled->isChecked());
    EXPECT_EQ(split_hours->value(), 3);
    EXPECT_NE(dialog->findChild<QPushButton*>("replay-buffer-button"), nullptr);
}

}  // namespace rabbitstudio
