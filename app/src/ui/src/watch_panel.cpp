#include "rabbitstudio/ui/watch_panel.hpp"

#include <utility>

#include <QComboBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include "rabbitstudio/ui/web_surface.hpp"

namespace rabbitstudio {
namespace {

QSettings settings() {
    return QSettings(QStringLiteral("Silly Rabbit Games Studio"), QStringLiteral("Silly Rabbit Music Player"));
}

QPushButton* small_button(const QString& text, const char* name, const QString& tip, QWidget* parent) {
    auto* button = new QPushButton(text, parent);
    button->setObjectName(name);
    button->setToolTip(tip);
    button->setMinimumWidth(34);
    button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    return button;
}

const std::pair<const char*, const char*> kSites[] = {
    {"YouTube Music", "https://music.youtube.com"}, {"YouTube", "https://www.youtube.com"},
    {"Spotify", "https://open.spotify.com"},        {"Apple Music", "https://music.apple.com"},
    {"TIDAL", "https://listen.tidal.com"},          {"Twitch", "https://www.twitch.tv"},
    {"Kick", "https://kick.com"},                   {"SoundCloud", "https://soundcloud.com"},
    {"Bandcamp", "https://bandcamp.com"},           {"Mixcloud", "https://www.mixcloud.com"},
    {"Netflix", "https://www.netflix.com"},         {"Disney+", "https://www.disneyplus.com"},
    {"Max (HBO)", "https://www.max.com"},           {"Hulu", "https://www.hulu.com"},
    {"Prime Video", "https://www.primevideo.com"},  {"Peacock", "https://www.peacocktv.com"},
    {"Paramount+", "https://www.paramountplus.com"}, {"ESPN+", "https://plus.espn.com"},
    {"Crunchyroll", "https://www.crunchyroll.com"}, {"Medal (game clips)", "https://medal.tv"},
};

}  // namespace

WatchPanel::WatchPanel(QWidget* parent) : QWidget(parent) {
    setObjectName("watch-panel");
    auto* layout = new QVBoxLayout(this);

    address_bar_ = new QWidget(this);
    address_bar_->setObjectName("web-address-bar");
    auto* address_row = new QHBoxLayout(address_bar_);
    address_row->setContentsMargins(0, 0, 0, 0);
    auto* back = small_button(QStringLiteral("<"), "web-back-button", tr("Back"), this);
    auto* reload = small_button(tr("Reload"), "web-reload-button", tr("Reload the page"), this);
    sites_ = new QComboBox(this);
    sites_->setObjectName("web-sites-combo");
    sites_->setToolTip(tr("Video and music websites"));
    sites_->setMinimumContentsLength(8);
    sites_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    sites_->addItem(tr("Sites..."), QString());
    for (const auto& [name, url] : kSites) sites_->addItem(QString::fromUtf8(name), QString::fromUtf8(url));
    address_ = new QLineEdit(this);
    address_->setObjectName("web-address-edit");
    address_->setPlaceholderText(tr("Web address, or words to search YouTube"));
    address_->setMinimumWidth(60);
    auto* go = small_button(tr("Go"), "web-go-button", tr("Open"), this);
    address_row->addWidget(back);
    address_row->addWidget(reload);
    address_row->addWidget(sites_);
    address_row->addWidget(address_, 1);
    address_row->addWidget(go);
    layout->addWidget(address_bar_);

    web_ = WebSurface::create(this);
    web_->setObjectName("web-surface");
    layout->addWidget(web_, 1);

    now_playing_ = new QLabel(tr("Pick a site to start watching"), this);
    now_playing_->setObjectName("watch-now-playing");
    now_playing_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    now_playing_->setMinimumWidth(40);
    layout->addWidget(now_playing_);

    auto* controls = new QHBoxLayout();
    auto* previous = small_button(QStringLiteral("|<"), "watch-previous-button", tr("Previous"), this);
    auto* rewind = small_button(QStringLiteral("-10s"), "watch-back-button", tr("Back 10 seconds"), this);
    play_ = small_button(tr("Play"), "watch-play-button", tr("Play or pause"), this);
    auto* forward = small_button(QStringLiteral("+10s"), "watch-forward-button", tr("Forward 10 seconds"), this);
    auto* next = small_button(QStringLiteral(">|"), "watch-next-button", tr("Next / skip"), this);
    repeat_ = small_button(tr("Repeat"), "watch-repeat-button", tr("Repeat this video"), this);
    repeat_->setCheckable(true);
    volume_ = new QSlider(Qt::Horizontal, this);
    volume_->setObjectName("watch-volume-slider");
    volume_->setRange(0, 100);
    volume_->setMinimumWidth(40);
    volume_->setValue(settings().value(QStringLiteral("watch/volume"), 100).toInt());
    auto* mini = small_button(tr("Mini"), "watch-mini-button", tr("Shrink to a small player"), this);
    mini->setCheckable(true);
    auto* on_top = small_button(tr("Boss mode"), "watch-on-top-button", tr("Keep the player on top of other windows"), this);
    on_top->setCheckable(true);
    for (auto* button : {previous, rewind, play_, forward, next, repeat_, mini, on_top}) controls->addWidget(button);
    controls->addWidget(new QLabel(tr("Volume"), this));
    controls->addWidget(volume_, 1);
    layout->addLayout(controls);

    connect(back, &QPushButton::clicked, this, [this] { web_->go_back(); });
    connect(reload, &QPushButton::clicked, this, [this] { web_->reload(); });
    connect(go, &QPushButton::clicked, this, [this] { open(address_->text()); });
    connect(address_, &QLineEdit::returnPressed, this, [this] { open(address_->text()); });
    connect(sites_, &QComboBox::activated, this, [this](int index) {
        const QString url = sites_->itemData(index).toString();
        if (!url.isEmpty()) open(url);
        sites_->setCurrentIndex(0);
    });
    connect(play_, &QPushButton::clicked, this, [this] {
        if (playing_) {
            pause();
            return;
        }
        site(QStringLiteral("play"));
        set_playing(true);
        if (on_started_playing) on_started_playing();
    });
    connect(previous, &QPushButton::clicked, this, [this] { site(QStringLiteral("skip"), QStringLiteral("'previous'")); });
    connect(next, &QPushButton::clicked, this, [this] { site(QStringLiteral("skip"), QStringLiteral("'next'")); });
    connect(rewind, &QPushButton::clicked, this, [this] { site(QStringLiteral("seek"), QStringLiteral("-10")); });
    connect(forward, &QPushButton::clicked, this, [this] { site(QStringLiteral("seek"), QStringLiteral("10")); });
    connect(repeat_, &QPushButton::toggled, this, [this](bool on) {
        repeat_on_ = on;
        site(QStringLiteral("loop"), on ? QStringLiteral("true") : QStringLiteral("false"));
    });
    connect(volume_, &QSlider::valueChanged, this, [this](int value) {
        site(QStringLiteral("volume"), QString::number(value / 100.0));
        settings().setValue(QStringLiteral("watch/volume"), value);
    });

    connect(mini, &QPushButton::toggled, this, [this](bool on) {
        QWidget* top = window();
        address_bar_->setVisible(!on);
        if (on) {
            normal_size_ = top->size();
            top->resize(top->minimumSizeHint().expandedTo(QSize(420, 320)).boundedTo(QSize(480, 360)));
        } else if (normal_size_.isValid()) {
            top->resize(normal_size_);
        }
    });
    connect(on_top, &QPushButton::toggled, this, [this](bool on) {
        QWidget* top = window();
        top->setWindowFlag(Qt::WindowStaysOnTopHint, on);
        top->show();  // changing window flags hides the window until shown again
    });

    web_->on_url_changed = [this](const QUrl& url) { address_->setText(url.toString()); };
    web_->on_title_changed = [this](const QString& title) {
        if (!title.isEmpty()) now_playing_->setText(title);
    };
    web_->on_problem = [this](const QString& message) { now_playing_->setText(message); };

    // Keep "now playing" and Play/Pause in step with the site while the tab is open.
    poll_ = new QTimer(this);
    poll_->setInterval(1500);
    connect(poll_, &QTimer::timeout, this, [this] {
        if (!isVisible() || !web_->available()) return;
        web_->run_script(site_control_script(QStringLiteral("nowPlaying")), [this](const QString& json) {
            const QJsonObject info = QJsonDocument::fromJson(json.toUtf8()).object();
            if (info.isEmpty()) return;
            const QString title = info.value(QStringLiteral("title")).toString();
            const QString artist = info.value(QStringLiteral("artist")).toString();
            now_playing_->setText(artist.isEmpty() ? title : title + QStringLiteral(" - ") + artist);
            const bool playing = info.value(QStringLiteral("playing")).toBool();
            if (playing && !playing_ && on_started_playing) on_started_playing();
            set_playing(playing);
        });
    });
    poll_->start();
}

void WatchPanel::open(const QString& typed) {
    const QUrl url = normalize_web_address(typed);
    if (url.isEmpty() || !url.isValid()) return;
    address_->setText(url.toString());
    web_->navigate(url);
    settings().setValue(QStringLiteral("watch/lastSite"), url.toString());
}

void WatchPanel::pause() {
    site(QStringLiteral("pause"));
    set_playing(false);
}

void WatchPanel::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    // The first visit opens the last site (YouTube Music to start with).
    if (web_->url().isEmpty()) {
        open(settings().value(QStringLiteral("watch/lastSite"), QStringLiteral("https://music.youtube.com")).toString());
    }
}

void WatchPanel::site(const QString& command, const QString& arguments) {
    web_->run_script(site_control_script(command, arguments));
}

void WatchPanel::set_playing(bool playing) {
    playing_ = playing;
    play_->setText(playing ? tr("Pause") : tr("Play"));
}

}  // namespace rabbitstudio
