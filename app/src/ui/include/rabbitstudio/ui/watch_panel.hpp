#pragma once

#include <functional>

#include <QSize>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QTimer;

namespace rabbitstudio {

class WebSurface;

// The Watch tab: video and music websites (YouTube, Twitch, Netflix, ...) with
// player buttons that work on the site.
class WatchPanel : public QWidget {
public:
    explicit WatchPanel(QWidget* parent = nullptr);

    // Opens a site, an address, or a YouTube search for plain words.
    void open(const QString& typed);
    void pause();
    WebSurface* surface() const noexcept { return web_; }

    // Called when the user starts something here, so local music can pause.
    std::function<void()> on_started_playing;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void site(const QString& command, const QString& arguments = {});
    void set_playing(bool playing);

    WebSurface* web_ = nullptr;
    QComboBox* sites_ = nullptr;
    QLineEdit* address_ = nullptr;
    QLabel* now_playing_ = nullptr;
    QPushButton* play_ = nullptr;
    QPushButton* repeat_ = nullptr;
    QSlider* volume_ = nullptr;
    QTimer* poll_ = nullptr;
    QWidget* address_bar_ = nullptr;
    QSize normal_size_;
    bool playing_ = false;
    bool repeat_on_ = false;
};

}  // namespace rabbitstudio
