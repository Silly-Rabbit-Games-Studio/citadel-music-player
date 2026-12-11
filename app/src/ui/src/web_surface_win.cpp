// Microsoft Edge WebView2 inside a Qt widget (Windows only).
#include "rabbitstudio/ui/web_surface.hpp"

#include <windows.h>

#include <WebView2.h>

#include <atomic>
#include <string>
#include <utility>

#include <QDir>
#include <QLabel>
#include <QPointer>
#include <QResizeEvent>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace rabbitstudio {
namespace {

// Minimal COM callback object for the WebView2 *Handler interfaces.
template <typename Interface, typename... Args>
class Handler final : public Interface {
public:
    using Function = std::function<HRESULT(Args...)>;
    explicit Handler(Function function) : function_(std::move(function)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override {
        if (object == nullptr) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(Interface)) {
            *object = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG left = --references_;
        if (left == 0) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE Invoke(Args... args) override { return function_ ? function_(args...) : S_OK; }

private:
    ~Handler() = default;
    Function function_;
    std::atomic<ULONG> references_{1};
};

// Creates a handler and hands ownership to WebView2 (which AddRefs it).
template <typename Interface, typename... Args>
class HandlerRef {
public:
    explicit HandlerRef(typename Handler<Interface, Args...>::Function function)
        : handler_(new Handler<Interface, Args...>(std::move(function))) {}
    ~HandlerRef() { handler_->Release(); }
    HandlerRef(const HandlerRef&) = delete;
    HandlerRef& operator=(const HandlerRef&) = delete;
    Interface* get() const { return handler_; }

private:
    Handler<Interface, Args...>* handler_;
};

QString take_string(LPWSTR value) {
    if (value == nullptr) return {};
    QString text = QString::fromWCharArray(value);
    CoTaskMemFree(value);
    return text;
}

std::wstring wide(const QString& text) { return text.toStdWString(); }

class WebView2Surface final : public WebSurface {
public:
    explicit WebView2Surface(QWidget* parent) : WebSurface(parent) {
        setAttribute(Qt::WA_NativeWindow);
        setAttribute(Qt::WA_NoSystemBackground);
        auto* layout = new QVBoxLayout(this);
        status_ = new QLabel(tr("Starting the web player..."), this);
        status_->setObjectName("web-notice-label");
        status_->setAlignment(Qt::AlignCenter);
        status_->setWordWrap(true);
        layout->addWidget(status_);
        start();
    }

    ~WebView2Surface() override {
        if (controller_ != nullptr) {
            controller_->Close();
            controller_->Release();
        }
        if (webview_ != nullptr) webview_->Release();
    }

    bool available() const override { return webview_ != nullptr; }

    void navigate(const QUrl& url) override {
        if (!url.isValid()) return;
        pending_url_ = url;
        if (webview_ != nullptr) webview_->Navigate(wide(url.toString()).c_str());
    }

    void go_back() override {
        BOOL can = FALSE;
        if (webview_ != nullptr && SUCCEEDED(webview_->get_CanGoBack(&can)) && can) webview_->GoBack();
    }

    void reload() override {
        if (webview_ != nullptr) webview_->Reload();
    }

    void run_script(const QString& script, ScriptResult done) override {
        if (webview_ == nullptr) {
            if (done) done(QStringLiteral("null"));
            return;
        }
        QPointer<WebView2Surface> self(this);
        HandlerRef<ICoreWebView2ExecuteScriptCompletedHandler, HRESULT, LPCWSTR> handler(
            [self, done](HRESULT result, LPCWSTR json) -> HRESULT {
                if (self && done) done(SUCCEEDED(result) && json ? QString::fromWCharArray(json) : QStringLiteral("null"));
                return S_OK;
            });
        webview_->ExecuteScript(wide(script).c_str(), handler.get());
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        WebSurface::resizeEvent(event);
        fit();
    }

    void showEvent(QShowEvent* event) override {
        WebSurface::showEvent(event);
        if (controller_ != nullptr) controller_->put_IsVisible(TRUE);
        fit();
    }

    void hideEvent(QHideEvent* event) override {
        WebSurface::hideEvent(event);
        if (controller_ != nullptr) controller_->put_IsVisible(FALSE);
    }

private:
    void start() {
        // Keep the audio inside the app's own processes so Discord and OBS app capture hear it,
        // and let websites start playing when asked by our Play button.
        qputenv("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
                QByteArrayLiteral("--disable-features=AudioServiceOutOfProcess --autoplay-policy=no-user-gesture-required"));
        const QString profile_folder = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                 .filePath(QStringLiteral("WebView2"));
        QDir().mkpath(profile_folder);

        QPointer<WebView2Surface> self(this);
        HandlerRef<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>
            created([self](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                if (!self) return S_OK;
                if (FAILED(result) || environment == nullptr) {
                    self->fail(tr("The web player needs the Microsoft Edge WebView2 Runtime. "
                                  "Install it from microsoft.com/edge/webview2, then restart."));
                    return S_OK;
                }
                self->create_controller(environment);
                return S_OK;
            });
        const HRESULT started =
            CreateCoreWebView2EnvironmentWithOptions(nullptr, wide(profile_folder).c_str(), nullptr, created.get());
        if (FAILED(started)) {
            fail(tr("The web player needs the Microsoft Edge WebView2 Runtime. "
                    "Install it from microsoft.com/edge/webview2, then restart."));
        }
    }

    void create_controller(ICoreWebView2Environment* environment) {
        QPointer<WebView2Surface> self(this);
        HandlerRef<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>
            ready([self](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                if (!self) return S_OK;
                if (FAILED(result) || controller == nullptr) {
                    self->fail(tr("The web player could not start (error 0x%1).")
                                   .arg(static_cast<unsigned long>(result), 8, 16, QLatin1Char('0')));
                    return S_OK;
                }
                self->attach(controller);
                return S_OK;
            });
        environment->CreateCoreWebView2Controller(reinterpret_cast<HWND>(winId()), ready.get());
    }

    void attach(ICoreWebView2Controller* controller) {
        controller_ = controller;
        controller_->AddRef();
        if (FAILED(controller_->get_CoreWebView2(&webview_)) || webview_ == nullptr) {
            fail(tr("The web player could not start."));
            return;
        }
        status_->hide();

        ICoreWebView2Settings* settings = nullptr;
        if (SUCCEEDED(webview_->get_Settings(&settings)) && settings != nullptr) {
            settings->put_AreDevToolsEnabled(FALSE);
            settings->put_IsStatusBarEnabled(FALSE);
            settings->Release();
        }

        webview_->AddScriptToExecuteOnDocumentCreated(wide(site_controls_source()).c_str(), nullptr);

        QPointer<WebView2Surface> self(this);
        HandlerRef<ICoreWebView2SourceChangedEventHandler, ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*>
            source([self](ICoreWebView2* view, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
                LPWSTR uri = nullptr;
                if (self && SUCCEEDED(view->get_Source(&uri))) self->set_url(QUrl(take_string(uri)));
                return S_OK;
            });
        EventRegistrationToken token{};
        webview_->add_SourceChanged(source.get(), &token);

        HandlerRef<ICoreWebView2DocumentTitleChangedEventHandler, ICoreWebView2*, IUnknown*> title(
            [self](ICoreWebView2* view, IUnknown*) -> HRESULT {
                LPWSTR text = nullptr;
                if (self && SUCCEEDED(view->get_DocumentTitle(&text))) self->set_title(take_string(text));
                return S_OK;
            });
        webview_->add_DocumentTitleChanged(title.get(), &token);

        // Pop-up links open in the same view instead of a separate browser window.
        HandlerRef<ICoreWebView2NewWindowRequestedEventHandler, ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*>
            popup([self](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                LPWSTR uri = nullptr;
                if (SUCCEEDED(args->get_Uri(&uri))) {
                    const QUrl target(take_string(uri));
                    if (target.scheme() == QStringLiteral("https")) {
                        args->put_Handled(TRUE);
                        if (self) self->navigate(target);
                    }
                }
                return S_OK;
            });
        webview_->add_NewWindowRequested(popup.get(), &token);

        HandlerRef<ICoreWebView2NavigationCompletedEventHandler, ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*>
            finished([self](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                BOOL ok = TRUE;
                if (self && SUCCEEDED(args->get_IsSuccess(&ok)) && !ok) {
                    self->report_problem(tr("This page could not be loaded. Check the address or your connection."));
                }
                return S_OK;
            });
        webview_->add_NavigationCompleted(finished.get(), &token);

        fit();
        controller_->put_IsVisible(isVisible() ? TRUE : FALSE);
        if (pending_url_.isValid()) webview_->Navigate(wide(pending_url_.toString()).c_str());
    }

    void fit() {
        if (controller_ == nullptr) return;
        const qreal scale = devicePixelRatioF();
        RECT bounds{0, 0, static_cast<LONG>(width() * scale), static_cast<LONG>(height() * scale)};
        controller_->put_Bounds(bounds);
    }

    void fail(const QString& message) {
        status_->setText(message);
        status_->show();
        report_problem(message);
    }

    QLabel* status_ = nullptr;
    ICoreWebView2Controller* controller_ = nullptr;
    ICoreWebView2* webview_ = nullptr;
    QUrl pending_url_;
};

}  // namespace

WebSurface* create_webview2_surface(QWidget* parent) { return new WebView2Surface(parent); }

}  // namespace rabbitstudio
