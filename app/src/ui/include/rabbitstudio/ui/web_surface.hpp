#pragma once

#include <functional>

#include <QString>
#include <QUrl>
#include <QWidget>

namespace rabbitstudio {

// Turns what the user typed into an https address ("youtube.com" -> "https://youtube.com").
// Returns an empty QUrl for blank input.
QUrl normalize_web_address(const QString& typed);

// JavaScript that calls one of the shared site controls (resources/web/site-controls.js),
// e.g. site_control_script("skip", "'next'").
QString site_control_script(const QString& command, const QString& arguments = {});

// The site-controls script itself, loaded from the app resources.
QString site_controls_source();

// A browser view for music and video websites. On Windows this is Microsoft Edge
// WebView2; elsewhere (and in invisible test runs) it only shows a short notice.
class WebSurface : public QWidget {
public:
    using ScriptResult = std::function<void(const QString& json)>;

    static WebSurface* create(QWidget* parent);

    virtual bool available() const = 0;
    virtual void navigate(const QUrl& url) = 0;
    virtual void go_back() = 0;
    virtual void reload() = 0;
    // Runs JavaScript in the page. The result arrives as JSON ("null" if none).
    virtual void run_script(const QString& script, ScriptResult done = {}) = 0;

    QUrl url() const { return url_; }
    QString title() const { return title_; }

    std::function<void(const QUrl&)> on_url_changed;
    std::function<void(const QString&)> on_title_changed;
    std::function<void(const QString&)> on_problem;

protected:
    explicit WebSurface(QWidget* parent) : QWidget(parent) {}
    void set_url(const QUrl& url);
    void set_title(const QString& title);
    void report_problem(const QString& message);

private:
    QUrl url_;
    QString title_;
};

#if defined(_WIN32)
WebSurface* create_webview2_surface(QWidget* parent);
#endif

}  // namespace rabbitstudio
