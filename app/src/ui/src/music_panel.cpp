#include "rabbitstudio/ui/music_panel.hpp"

#include "rabbitstudio/ui/web_surface.hpp"

#include <algorithm>

#include <QAudioDevice>
#include <QAudioOutput>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSplitter>
#include <QVBoxLayout>
#include <QVideoWidget>

namespace rabbitstudio {
namespace {

QSettings settings() {
    return QSettings(QStringLiteral("Silly Rabbit Games Studio"), QStringLiteral("Silly Rabbit Music Player"));
}

QString clock(qint64 ms) {
    const qint64 seconds = ms / 1000;
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

QPushButton* transport_button(const QString& text, const char* name, const QString& tip, QWidget* parent) {
    auto* button = new QPushButton(text, parent);
    button->setObjectName(name);
    button->setToolTip(tip);
    // Let the buttons shrink so the player fits a small window.
    button->setMinimumWidth(34);
    button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    return button;
}

const QString kSystemDefault = QStringLiteral("System default");

}  // namespace

// Video area for local files: double-click toggles full screen, Esc leaves it.
class VideoView final : public QVideoWidget {
public:
    using QVideoWidget::QVideoWidget;

protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override {
        setFullScreen(!isFullScreen());
        event->accept();
    }
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Escape && isFullScreen()) {
            setFullScreen(false);
            event->accept();
            return;
        }
        QVideoWidget::keyPressEvent(event);
    }
};

MusicPanel::MusicPanel(QWidget* parent) : QWidget(parent) {
    setObjectName("music-panel");
    player_ = new QMediaPlayer(this);
    audio_ = new QAudioOutput(this);
    player_->setAudioOutput(audio_);
    devices_ = new QMediaDevices(this);

    auto* layout = new QVBoxLayout(this);

    now_playing_ = new QLabel(QStringLiteral("Nothing playing"), this);
    now_playing_->setObjectName("music-now-playing");
    QFont big = now_playing_->font();
    big.setPointSizeF(big.pointSizeF() * 1.3);
    big.setBold(true);
    now_playing_->setFont(big);
    // Long titles are cut off instead of widening the window.
    now_playing_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    now_playing_->setMinimumWidth(40);
    layout->addWidget(now_playing_);

    auto* seek_row = new QHBoxLayout();
    seek_ = new QSlider(Qt::Horizontal, this);
    seek_->setObjectName("music-seek-slider");
    seek_->setRange(0, 0);
    seek_->setMinimumWidth(60);
    time_ = new QLabel(QStringLiteral("0:00 / 0:00"), this);
    time_->setObjectName("music-time-label");
    seek_row->addWidget(seek_, 1);
    seek_row->addWidget(time_);
    layout->addLayout(seek_row);

    auto* transport = new QHBoxLayout();
    auto* previous = transport_button(QStringLiteral("|<"), "music-previous-button", tr("Previous track"), this);
    auto* back = transport_button(QStringLiteral("-10s"), "music-back-button", tr("Back 10 seconds"), this);
    play_ = transport_button(QStringLiteral("Play"), "music-play-button", tr("Play or pause"), this);
    auto* stop_button = transport_button(QStringLiteral("Stop"), "music-stop-button", tr("Stop"), this);
    auto* forward = transport_button(QStringLiteral("+10s"), "music-forward-button", tr("Forward 10 seconds"), this);
    auto* next = transport_button(QStringLiteral(">|"), "music-next-button", tr("Next track"), this);
    shuffle_ = transport_button(QStringLiteral("Shuffle"), "music-shuffle-button", tr("Shuffle"), this);
    shuffle_->setCheckable(true);
    repeat_ = transport_button(QStringLiteral("Repeat: off"), "music-repeat-button", tr("Repeat off / one / all"), this);
    for (auto* button : {previous, back, play_, stop_button, forward, next, shuffle_, repeat_}) {
        transport->addWidget(button);
    }
    transport->addStretch();
    layout->addLayout(transport);

    auto* audio_row = new QHBoxLayout();
    audio_row->addWidget(new QLabel(tr("Volume"), this));
    volume_ = new QSlider(Qt::Horizontal, this);
    volume_->setObjectName("music-volume-slider");
    volume_->setRange(0, 100);
    volume_->setMinimumWidth(40);
    audio_row->addWidget(volume_, 1);
    audio_row->addWidget(new QLabel(tr("OUT"), this));
    outputs_ = new QComboBox(this);
    outputs_->setObjectName("music-output-combo");
    outputs_->setToolTip(tr("Send music to another device, such as a virtual cable for Discord or OBS"));
    outputs_->setMinimumContentsLength(6);
    outputs_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    audio_row->addWidget(outputs_, 1);
    layout->addLayout(audio_row);

    // "My files" and "Websites" share the transport buttons above.
    sources_ = new QTabWidget(this);
    sources_->setObjectName("music-source-tabs");
    auto* files_page = new QWidget(sources_);
    auto* files_layout = new QVBoxLayout(files_page);
    files_layout->setContentsMargins(0, 0, 0, 0);
    auto* list_row = new QHBoxLayout();
    auto* add = transport_button(tr("Add files..."), "music-add-button", tr("Add songs or videos from this PC"), this);
    auto* remove = transport_button(tr("Remove"), "music-remove-button", tr("Remove the selected track"), this);
    auto* clear = transport_button(tr("Clear"), "music-clear-button", tr("Empty the playlist"), this);
    list_row->addWidget(add);
    list_row->addWidget(remove);
    list_row->addWidget(clear);
    list_row->addStretch();
    files_layout->addLayout(list_row);

    // Videos show above the playlist; songs leave the whole space to the list.
    auto* files_split = new QSplitter(Qt::Vertical, files_page);
    files_split->setObjectName("music-files-splitter");
    video_ = new VideoView(files_split);
    video_->setObjectName("music-video-widget");
    video_->setMinimumHeight(80);
    video_->setToolTip(tr("Double-click for full screen (Esc to leave)"));
    video_->hide();
    player_->setVideoOutput(video_);
    list_ = new QListWidget(files_split);
    list_->setObjectName("music-track-list");
    files_split->addWidget(video_);
    files_split->addWidget(list_);
    files_split->setStretchFactor(0, 3);
    files_split->setStretchFactor(1, 1);
    files_layout->addWidget(files_split, 1);
    sources_->addTab(files_page, tr("My files"));
    sources_->addTab(create_web_page(), tr("Websites"));
    layout->addWidget(sources_, 1);

    auto stored = settings();
    const int volume = stored.value(QStringLiteral("music/volume"), 80).toInt();
    volume_->setValue(volume);
    audio_->setVolume(static_cast<float>(volume) / 100.0f);
    last_folder_ = stored.value(QStringLiteral("music/lastFolder")).toString();
    refresh_outputs();
    set_output_device(stored.value(QStringLiteral("music/output")).toString());

    connect(add, &QPushButton::clicked, this, [this] { choose_files(); });
    connect(remove, &QPushButton::clicked, this, [this] {
        const int row = list_->currentRow();
        if (row < 0) return;
        const bool was_current = row == playlist_.index();
        playlist_.remove(row);
        if (was_current) load_current(false);
        refresh_list();
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        player_->stop();
        player_->setSource(QUrl());
        playlist_.clear();
        refresh_list();
        refresh_now_playing();
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        play_index(list_->row(item));
    });
    connect(play_, &QPushButton::clicked, this, [this] {
        if (web_active()) {
            web_->run_script(site_control_script(web_playing_ ? QStringLiteral("pause") : QStringLiteral("play")));
            web_playing_ = !web_playing_;
            play_->setText(web_playing_ ? tr("Pause") : tr("Play"));
            return;
        }
        toggle_play();
    });
    connect(stop_button, &QPushButton::clicked, this, [this] {
        if (web_active()) web_->run_script(site_control_script(QStringLiteral("pause")));
        else stop();
    });
    connect(next, &QPushButton::clicked, this, [this] {
        if (web_active()) web_->run_script(site_control_script(QStringLiteral("skip"), QStringLiteral("'next'")));
        else next_track();
    });
    connect(previous, &QPushButton::clicked, this, [this] {
        if (web_active()) web_->run_script(site_control_script(QStringLiteral("skip"), QStringLiteral("'previous'")));
        else previous_track();
    });
    connect(back, &QPushButton::clicked, this, [this] {
        if (web_active()) web_->run_script(site_control_script(QStringLiteral("seek"), QStringLiteral("-10")));
        else player_->setPosition(std::max<qint64>(0, player_->position() - 10000));
    });
    connect(forward, &QPushButton::clicked, this, [this] {
        if (web_active()) web_->run_script(site_control_script(QStringLiteral("seek"), QStringLiteral("10")));
        else player_->setPosition(player_->position() + 10000);
    });
    connect(shuffle_, &QPushButton::toggled, this, [this](bool on) { playlist_.set_shuffle(on); });
    connect(repeat_, &QPushButton::clicked, this, [this] {
        cycle_repeat();
        web_->run_script(site_control_script(QStringLiteral("loop"),
                                             playlist_.repeat_mode() == music::RepeatMode::Off ? QStringLiteral("false")
                                                                                              : QStringLiteral("true")));
    });
    connect(volume_, &QSlider::valueChanged, this, [this](int value) {
        audio_->setVolume(static_cast<float>(value) / 100.0f);
        web_->run_script(site_control_script(QStringLiteral("volume"), QString::number(value / 100.0)));
        settings().setValue(QStringLiteral("music/volume"), value);
    });
    connect(outputs_, &QComboBox::activated, this, [this](int) {
        const QString choice = outputs_->currentText();
        set_output_device(choice == kSystemDefault ? QString() : choice);
        settings().setValue(QStringLiteral("music/output"), choice == kSystemDefault ? QString() : choice);
    });
    connect(devices_, &QMediaDevices::audioOutputsChanged, this, [this] {
        refresh_outputs();
        set_output_device(settings().value(QStringLiteral("music/output")).toString());
    });
    connect(seek_, &QSlider::sliderMoved, this, [this](int value) { player_->setPosition(value); });
    connect(player_, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        seek_->setRange(0, static_cast<int>(duration));
    });
    connect(player_, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
        if (!seek_->isSliderDown()) seek_->setValue(static_cast<int>(position));
        time_->setText(clock(position) + QStringLiteral(" / ") + clock(player_->duration()));
    });
    connect(player_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        play_->setText(state == QMediaPlayer::PlayingState ? tr("Pause") : tr("Play"));
    });
    connect(player_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia) next_track(true);
    });
    connect(player_, &QMediaPlayer::hasVideoChanged, this, [this](bool video) { video_->setVisible(video); });
    connect(player_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& message) {
        now_playing_->setText(tr("Can't play this file: %1").arg(message));
    });
}

int MusicPanel::add_files(const QStringList& paths) {
    std::vector<music::Track> tracks;
    for (const QString& path : paths) {
        const QFileInfo info(path);
        const QString absolute = info.absoluteFilePath();
        tracks.push_back({absolute.toStdString(), info.completeBaseName().toStdString(), absolute.toStdString()});
    }
    const bool was_empty = playlist_.empty();
    const auto added = playlist_.add(tracks);
    refresh_list();
    if (was_empty && !playlist_.empty()) load_current(false);
    return static_cast<int>(added);
}

void MusicPanel::play_index(int index) {
    if (!playlist_.select(index)) return;
    load_current(true);
}

bool MusicPanel::web_active() const { return sources_->currentIndex() == 1; }

void MusicPanel::open_website(const QString& typed) {
    const QUrl url = normalize_web_address(typed);
    if (!url.isValid() || url.isEmpty()) return;
    player_->pause();  // one thing plays at a time
    sources_->setCurrentIndex(1);
    address_->setText(url.toString());
    web_->navigate(url);
    settings().setValue(QStringLiteral("music/lastWebsite"), url.toString());
}

QWidget* MusicPanel::create_web_page() {
    auto* page = new QWidget(this);
    auto* page_layout = new QVBoxLayout(page);
    page_layout->setContentsMargins(0, 0, 0, 0);

    auto* row = new QHBoxLayout();
    auto* back = transport_button(QStringLiteral("<"), "web-back-button", tr("Back"), page);
    auto* reload = transport_button(QStringLiteral("Reload"), "web-reload-button", tr("Reload the page"), page);
    sites_ = new QComboBox(page);
    sites_->setObjectName("web-sites-combo");
    sites_->setToolTip(tr("Music and video websites"));
    sites_->setMinimumContentsLength(6);
    sites_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    sites_->addItem(tr("Sites..."), QString());
    const std::pair<const char*, const char*> sites[] = {
        {"YouTube Music", "https://music.youtube.com"},  {"YouTube", "https://www.youtube.com"},
        {"Spotify", "https://open.spotify.com"},         {"SoundCloud", "https://soundcloud.com"},
        {"Apple Music", "https://music.apple.com"},      {"TIDAL", "https://listen.tidal.com"},
        {"Bandcamp", "https://bandcamp.com"},            {"Mixcloud", "https://www.mixcloud.com"},
        {"Twitch", "https://www.twitch.tv"},             {"Kick", "https://kick.com"},
        {"Netflix", "https://www.netflix.com"},          {"Disney+", "https://www.disneyplus.com"},
        {"Max (HBO)", "https://www.max.com"},            {"Hulu", "https://www.hulu.com"},
        {"Prime Video", "https://www.primevideo.com"},   {"Peacock", "https://www.peacocktv.com"},
        {"Paramount+", "https://www.paramountplus.com"}, {"ESPN+", "https://plus.espn.com"},
        {"Crunchyroll", "https://www.crunchyroll.com"},
    };
    for (const auto& [name, url] : sites) sites_->addItem(QString::fromUtf8(name), QString::fromUtf8(url));
    address_ = new QLineEdit(page);
    address_->setObjectName("web-address-edit");
    address_->setPlaceholderText(tr("Web address, or words to search YouTube"));
    address_->setMinimumWidth(60);
    auto* go = transport_button(tr("Go"), "web-go-button", tr("Open"), page);
    row->addWidget(back);
    row->addWidget(reload);
    row->addWidget(sites_);
    row->addWidget(address_, 1);
    row->addWidget(go);
    page_layout->addLayout(row);

    web_ = WebSurface::create(page);
    web_->setObjectName("web-surface");
    page_layout->addWidget(web_, 1);

    connect(back, &QPushButton::clicked, this, [this] { web_->go_back(); });
    connect(reload, &QPushButton::clicked, this, [this] { web_->reload(); });
    connect(go, &QPushButton::clicked, this, [this] { open_website(address_->text()); });
    connect(address_, &QLineEdit::returnPressed, this, [this] { open_website(address_->text()); });
    connect(sites_, &QComboBox::activated, this, [this](int index) {
        const QString url = sites_->itemData(index).toString();
        if (!url.isEmpty()) open_website(url);
        sites_->setCurrentIndex(0);
    });
    web_->on_url_changed = [this](const QUrl& url) { address_->setText(url.toString()); };
    web_->on_problem = [this](const QString& message) { now_playing_->setText(message); };

    // Keep "now playing" and the Play/Pause button in step with the website.
    web_timer_ = new QTimer(this);
    web_timer_->setInterval(1500);
    connect(web_timer_, &QTimer::timeout, this, [this] {
        if (!web_active() || !web_->available()) return;
        web_->run_script(site_control_script(QStringLiteral("nowPlaying")), [this](const QString& json) {
            const QJsonObject info = QJsonDocument::fromJson(json.toUtf8()).object();
            if (info.isEmpty()) return;
            const QString title = info.value(QStringLiteral("title")).toString();
            const QString artist = info.value(QStringLiteral("artist")).toString();
            now_playing_->setText(artist.isEmpty() ? title : title + QStringLiteral(" - ") + artist);
            web_playing_ = info.value(QStringLiteral("playing")).toBool();
            play_->setText(web_playing_ ? tr("Pause") : tr("Play"));
        });
    });
    web_timer_->start();

    // Opening the Websites tab the first time loads the last site (YouTube to start with).
    connect(sources_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index == 1 && web_->url().isEmpty()) {
            open_website(settings().value(QStringLiteral("music/lastWebsite"), QStringLiteral("https://music.youtube.com")).toString());
        }
        if (index == 0) {
            refresh_now_playing();
            play_->setText(player_->playbackState() == QMediaPlayer::PlayingState ? tr("Pause") : tr("Play"));
        }
    });
    return page;
}

void MusicPanel::toggle_play() {
    if (playlist_.empty()) return;
    if (player_->playbackState() == QMediaPlayer::PlayingState) {
        player_->pause();
        return;
    }
    if (player_->source().isEmpty()) load_current(false);
    player_->play();
}

void MusicPanel::stop() { player_->stop(); }

void MusicPanel::next_track(bool ended) {
    if (playlist_.next(ended)) {
        load_current(true);
    } else if (ended) {
        player_->stop();
    }
}

void MusicPanel::previous_track() {
    if (player_->position() > 3000) {
        player_->setPosition(0);
        return;
    }
    if (playlist_.previous()) load_current(true);
}

void MusicPanel::set_output_device(const QString& description) {
    QAudioDevice chosen = QMediaDevices::defaultAudioOutput();
    int combo_index = 0;
    if (!description.isEmpty()) {
        const auto devices = QMediaDevices::audioOutputs();
        for (const auto& device : devices) {
            if (device.description() == description) {
                chosen = device;
                combo_index = outputs_->findText(description);
                break;
            }
        }
    }
    audio_->setDevice(chosen);
    outputs_->setCurrentIndex(std::max(0, combo_index));
}

void MusicPanel::choose_files() {
    const QStringList paths = QFileDialog::getOpenFileNames(
        this, tr("Add music"), last_folder_,
        tr("Audio and video (*.mp3 *.m4a *.aac *.flac *.wav *.ogg *.opus *.wma *.mp4 *.m4v *.mkv *.webm *.mov);;All files (*)"));
    if (paths.isEmpty()) return;
    last_folder_ = QFileInfo(paths.front()).absolutePath();
    settings().setValue(QStringLiteral("music/lastFolder"), last_folder_);
    add_files(paths);
}

void MusicPanel::refresh_list() {
    list_->clear();
    const auto& tracks = playlist_.tracks();
    for (std::size_t i = 0; i < tracks.size(); ++i) {
        auto* item = new QListWidgetItem(QStringLiteral("%1. %2").arg(i + 1).arg(QString::fromStdString(tracks[i].title)), list_);
        item->setToolTip(QString::fromStdString(tracks[i].path));
        if (static_cast<int>(i) == playlist_.index()) {
            QFont bold = item->font();
            bold.setBold(true);
            item->setFont(bold);
        }
    }
    if (playlist_.index() >= 0) list_->setCurrentRow(playlist_.index());
}

void MusicPanel::refresh_outputs() {
    const QString previous = outputs_->currentText();
    outputs_->clear();
    outputs_->addItem(kSystemDefault);
    for (const auto& device : QMediaDevices::audioOutputs()) outputs_->addItem(device.description());
    const int index = outputs_->findText(previous);
    outputs_->setCurrentIndex(index < 0 ? 0 : index);
}

void MusicPanel::refresh_now_playing() {
    const auto track = playlist_.current();
    now_playing_->setText(track ? QString::fromStdString(track->title) : tr("Nothing playing"));
}

void MusicPanel::load_current(bool autoplay) {
    const auto track = playlist_.current();
    if (!track) {
        player_->stop();
        player_->setSource(QUrl());
    } else {
        player_->setSource(QUrl::fromLocalFile(QString::fromStdString(track->path)));
        if (autoplay) {
            if (web_ != nullptr) web_->run_script(site_control_script(QStringLiteral("pause")));
            web_playing_ = false;
            player_->play();
        }
    }
    refresh_list();
    refresh_now_playing();
}

void MusicPanel::cycle_repeat() {
    switch (playlist_.repeat_mode()) {
    case music::RepeatMode::Off:
        playlist_.set_repeat_mode(music::RepeatMode::All);
        repeat_->setText(tr("Repeat: all"));
        break;
    case music::RepeatMode::All:
        playlist_.set_repeat_mode(music::RepeatMode::One);
        repeat_->setText(tr("Repeat: one"));
        break;
    case music::RepeatMode::One:
        playlist_.set_repeat_mode(music::RepeatMode::Off);
        repeat_->setText(tr("Repeat: off"));
        break;
    }
}

}  // namespace rabbitstudio
