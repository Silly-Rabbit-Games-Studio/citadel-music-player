#include "rabbitstudio/ui/web_surface.hpp"

#include <QFile>
#include <QGuiApplication>
#include <QLabel>
#include <QVBoxLayout>

namespace rabbitstudio {

QUrl normalize_web_address(const QString& typed) {
    QString value = typed.trimmed();
    if (value.isEmpty()) return {};
    if (value.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)) value = value.mid(7);
    if (!value.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
        // Words without a dot are a search, like typing into a browser.
        if (!value.contains(QLatin1Char('.')) || value.contains(QLatin1Char(' '))) {
            QUrl search(QStringLiteral("https://www.youtube.com/results"));
            search.setQuery(QStringLiteral("search_query=") + QString::fromLatin1(QUrl::toPercentEncoding(value)));
            return search;
        }
        value = QStringLiteral("https://") + value;
    }
    return QUrl(value);
}

QString site_control_script(const QString& command, const QString& arguments) {
    return QStringLiteral("(window.__citadelSite ? window.__citadelSite.%1(%2) : null)").arg(command, arguments);
}

QString site_controls_source() {
    QFile file(QStringLiteral(":/rabbitstudio/web/site-controls.js"));
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(file.readAll());
}

void WebSurface::set_url(const QUrl& url) {
    if (url == url_) return;
    url_ = url;
    if (on_url_changed) on_url_changed(url_);
}

void WebSurface::set_title(const QString& title) {
    if (title == title_) return;
    title_ = title;
    if (on_title_changed) on_title_changed(title_);
}

void WebSurface::report_problem(const QString& message) {
    if (on_problem) on_problem(message);
}

namespace {

// Used where no browser engine is available: shows a notice instead of a page.
class NoticeSurface final : public WebSurface {
public:
    explicit NoticeSurface(QWidget* parent) : WebSurface(parent) {
        auto* layout = new QVBoxLayout(this);
        auto* notice = new QLabel(
            tr("Websites such as YouTube play here on Windows (uses Microsoft Edge WebView2)."), this);
        notice->setObjectName("web-notice-label");
        notice->setAlignment(Qt::AlignCenter);
        notice->setWordWrap(true);
        layout->addWidget(notice);
    }
    bool available() const override { return false; }
    void navigate(const QUrl& url) override { set_url(url); }
    void go_back() override {}
    void reload() override {}
    void run_script(const QString&, ScriptResult done) override {
        if (done) done(QStringLiteral("null"));
    }
};

}  // namespace

WebSurface* WebSurface::create(QWidget* parent) {
#if defined(_WIN32)
    // Only on the real Windows desktop; invisible test runs use the notice.
    if (QGuiApplication::platformName() == QStringLiteral("windows")) return create_webview2_surface(parent);
#endif
    return new NoticeSurface(parent);
}

}  // namespace rabbitstudio
