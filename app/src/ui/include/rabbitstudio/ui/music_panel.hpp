#pragma once

#include <functional>

#include <QSize>
#include <QStringList>
#include <QWidget>

#include "rabbitstudio/music/playlist.hpp"

class QAudioOutput;
class QComboBox;
class QLabel;
class QListWidget;
class QMediaDevices;
class QMediaPlayer;
class QPushButton;
class QSlider;

namespace rabbitstudio {

class VideoView;
class SpectrumWidget;

// The Music tab: local playlist with Winamp-style transport controls, a volume
// slider and an output-device picker (so music can go to a virtual cable for
// Discord/OBS).
class MusicPanel : public QWidget {
public:
    explicit MusicPanel(QWidget* parent = nullptr);

    // Adds local files to the playlist. Returns how many were new.
    int add_files(const QStringList& paths);
    void play_index(int index);
    void toggle_play();
    void stop();
    void next_track(bool ended = false);
    void previous_track();
    void set_output_device(const QString& description);
    // Mini mode: only the deck (title, visualizer, buttons) stays visible.
    void set_mini(bool on);

    // Called when a local song or video starts, so the Watch tab can pause.
    std::function<void()> on_started_playing;

    const music::Playlist& playlist() const noexcept { return playlist_; }
    QMediaPlayer* player() const noexcept { return player_; }

private:
    void choose_files();
    void refresh_list();
    void refresh_outputs();
    void refresh_now_playing();
    void load_current(bool autoplay);
    void cycle_repeat();
    void attach_visualizer();

    music::Playlist playlist_;
    QMediaPlayer* player_ = nullptr;
    QAudioOutput* audio_ = nullptr;
    QMediaDevices* devices_ = nullptr;
    QListWidget* list_ = nullptr;
    QLabel* now_playing_ = nullptr;
    QLabel* time_ = nullptr;
    QSlider* seek_ = nullptr;
    QSlider* volume_ = nullptr;
    QComboBox* outputs_ = nullptr;
    QPushButton* play_ = nullptr;
    QPushButton* shuffle_ = nullptr;
    QPushButton* repeat_ = nullptr;
    QString last_folder_;
    VideoView* video_ = nullptr;
    SpectrumWidget* spectrum_ = nullptr;
    QWidget* library_ = nullptr;
    QSize normal_size_;
};

}  // namespace rabbitstudio
