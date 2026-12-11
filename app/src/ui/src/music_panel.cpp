#include "rabbitstudio/ui/music_panel.hpp"

#include "rabbitstudio/music/spectrum.hpp"
#include "rabbitstudio/ui/spectrum_widget.hpp"

#include <algorithm>

#include <QAudioBuffer>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QUrl>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSplitter>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QtGlobal>
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAudioBufferOutput>
#endif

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
    // Classic dark deck look: green LCD text, grey bevelled buttons.
    setStyleSheet(QStringLiteral(
        "#music-panel { background: #15181d; }"
        "#music-panel QLabel { color: #b8c4d0; }"
        "#music-panel #music-now-playing, #music-panel #music-time-label {"
        "  color: #00e640; background: #000; border: 1px solid #2c3440; padding: 4px 6px;"
        "  font-family: 'Consolas', 'Courier New', monospace; }"
        "#music-panel QPushButton { color: #dfe6ee; background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "  stop:0 #4a5260, stop:1 #2b313a); border: 1px solid #0d0f12; border-top-color: #6b7482;"
        "  border-left-color: #6b7482; padding: 4px 6px; }"
        "#music-panel QPushButton:pressed, #music-panel QPushButton:checked { background: #1d2229;"
        "  border-top-color: #0d0f12; border-left-color: #0d0f12; border-bottom-color: #6b7482;"
        "  border-right-color: #6b7482; color: #00e640; }"
        "#music-panel QListWidget { background: #000; color: #00e640; border: 1px solid #2c3440;"
        "  font-family: 'Consolas', 'Courier New', monospace; }"
        "#music-panel QListWidget::item:selected { background: #1b3d8f; color: #fff; }"
        "#music-panel QComboBox { background: #000; color: #00e640; border: 1px solid #2c3440; padding: 2px 4px; }"
        "#music-panel QSlider::groove:horizontal { height: 6px; background: #000; border: 1px solid #2c3440; }"
        "#music-panel QSlider::handle:horizontal { width: 12px; margin: -5px 0; background: #b8c4d0;"
        "  border: 1px solid #0d0f12; }"
        "#music-panel QSlider::sub-page:horizontal { background: #00a830; }"));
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
    // Deck: the LCD (title + time) on the left, the visualizer on the right.
    auto* deck = new QHBoxLayout();
    auto* lcd = new QVBoxLayout();
    lcd->setSpacing(2);
    lcd->addWidget(now_playing_);
    deck->addLayout(lcd, 3);
    spectrum_ = new SpectrumWidget(20, this);
    deck->addWidget(spectrum_, 2);
    layout->addLayout(deck);
    attach_visualizer();

    auto* seek_row = new QHBoxLayout();
    seek_ = new QSlider(Qt::Horizontal, this);
    seek_->setObjectName("music-seek-slider");
    seek_->setRange(0, 0);
    seek_->setMinimumWidth(60);
    time_ = new QLabel(QStringLiteral("0:00 / 0:00"), this);
    time_->setObjectName("music-time-label");
    lcd->addWidget(time_);
    seek_row->addWidget(seek_, 1);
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
    auto* mini = transport_button(tr("Mini"), "music-mini-button", tr("Small player: hide the playlist"), this);
    mini->setCheckable(true);
    auto* on_top = transport_button(tr("Boss mode"), "music-on-top-button", tr("Keep the player on top of other windows"), this);
    on_top->setCheckable(true);
    connect(mini, &QPushButton::toggled, this, [this](bool on) { set_mini(on); });
    connect(on_top, &QPushButton::toggled, this, [this](bool on) {
        QWidget* top = window();
        top->setWindowFlag(Qt::WindowStaysOnTopHint, on);
        top->show();  // changing window flags hides the window until shown again
    });
    for (auto* button : {previous, back, play_, stop_button, forward, next}) {
        transport->addWidget(button);
    }
    transport->addStretch();
    layout->addLayout(transport);
    auto* modes = new QHBoxLayout();
    for (auto* button : {shuffle_, repeat_, mini, on_top}) modes->addWidget(button);
    modes->addStretch();
    layout->addLayout(modes);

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

    // Playlist area; Mini mode hides it for a small deck-only player.
    library_ = new QWidget(this);
    library_->setObjectName("music-library");
    auto* library_layout = new QVBoxLayout(library_);
    library_layout->setContentsMargins(0, 0, 0, 0);
    auto* list_row = new QHBoxLayout();
    auto* add = transport_button(tr("Add files..."), "music-add-button", tr("Add songs or videos from this PC"), this);
    auto* remove = transport_button(tr("Remove"), "music-remove-button", tr("Remove the selected track"), this);
    auto* clear = transport_button(tr("Clear"), "music-clear-button", tr("Empty the playlist"), this);
    list_row->addWidget(add);
    list_row->addWidget(remove);
    list_row->addWidget(clear);
    list_row->addStretch();
    library_layout->addLayout(list_row);

    // Videos show above the playlist; songs leave the whole space to the list.
    auto* files_split = new QSplitter(Qt::Vertical, library_);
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
    library_layout->addWidget(files_split, 1);
    layout->addWidget(library_, 1);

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
    connect(play_, &QPushButton::clicked, this, [this] { toggle_play(); });
    connect(stop_button, &QPushButton::clicked, this, [this] { stop(); });
    connect(next, &QPushButton::clicked, this, [this] { next_track(); });
    connect(previous, &QPushButton::clicked, this, [this] { previous_track(); });
    connect(back, &QPushButton::clicked, this, [this] { player_->setPosition(std::max<qint64>(0, player_->position() - 10000)); });
    connect(forward, &QPushButton::clicked, this, [this] { player_->setPosition(player_->position() + 10000); });
    connect(shuffle_, &QPushButton::toggled, this, [this](bool on) { playlist_.set_shuffle(on); });
    connect(repeat_, &QPushButton::clicked, this, [this] { cycle_repeat(); });
    connect(volume_, &QSlider::valueChanged, this, [this](int value) {
        audio_->setVolume(static_cast<float>(value) / 100.0f);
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
    connect(player_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state != QMediaPlayer::PlayingState) spectrum_->clear();
    });
    connect(player_, &QMediaPlayer::hasVideoChanged, this, [this](bool video) { video_->setVisible(video); });
    connect(player_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state == QMediaPlayer::PlayingState && on_started_playing) on_started_playing();
    });
    connect(player_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& message) {
        now_playing_->setText(tr("Can't play this file: %1").arg(message));
    });
}

void MusicPanel::set_mini(bool on) {
    QWidget* top = window();
    if (on) {
        normal_size_ = top->size();
        library_->hide();
        top->adjustSize();
        top->resize(std::max(top->minimumSizeHint().width(), 420), top->minimumSizeHint().height());
    } else {
        library_->show();
        if (normal_size_.isValid()) top->resize(normal_size_);
    }
}

void MusicPanel::attach_visualizer() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // Qt hands us a copy of the audio being played; turn it into bars ~30 times a second.
    auto* tap = new QAudioBufferOutput(this);
    player_->setAudioBufferOutput(tap);
    connect(tap, &QAudioBufferOutput::audioBufferReceived, this, [this](const QAudioBuffer& buffer) {
        if (!spectrum_->isVisible() || !buffer.isValid()) return;
        const QAudioFormat format = buffer.format();
        const int channels = format.channelCount();
        const auto frames = static_cast<std::size_t>(buffer.frameCount());
        std::vector<float> samples(frames * static_cast<std::size_t>(std::max(channels, 1)));
        const std::size_t count = std::min<std::size_t>(samples.size(), static_cast<std::size_t>(buffer.sampleCount()));
        for (std::size_t i = 0; i < count; ++i) {
            switch (format.sampleFormat()) {
            case QAudioFormat::Float: samples[i] = buffer.constData<float>()[i]; break;
            case QAudioFormat::Int16: samples[i] = static_cast<float>(buffer.constData<qint16>()[i]) / 32768.0f; break;
            case QAudioFormat::Int32:
                samples[i] = static_cast<float>(static_cast<double>(buffer.constData<qint32>()[i]) / 2147483648.0);
                break;
            case QAudioFormat::UInt8: samples[i] = (static_cast<float>(buffer.constData<quint8>()[i]) - 128.0f) / 128.0f; break;
            default: return;
            }
        }
        spectrum_->set_levels(music::spectrum_bands(samples.data(), frames, channels, format.sampleRate(), 20));
    });
#endif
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
        if (autoplay) player_->play();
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
