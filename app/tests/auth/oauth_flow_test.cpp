#include <string>

#include <gtest/gtest.h>

#include "rabbitstudio/auth/oauth_flow.hpp"
#include "rabbitstudio/platforms/provider_registry.hpp"

namespace rabbitstudio {
namespace {

class FakeBrowser final : public BrowserLauncher {
public:
    Result<void> open(std::string_view url) override {
        url_ = std::string(url);
        return {};
    }

    std::string url_;
};

class FakeLoopback final : public LoopbackServer {
public:
    explicit FakeLoopback(const FakeBrowser& browser) : browser_(browser) {}

    Result<std::string> wait_for_redirect(std::chrono::seconds) override {
        const auto state_marker = std::string("state=");
        const auto start = browser_.url_.find(state_marker);
        if (start == std::string::npos) {
            return Error{ErrorCode::Internal, "Test browser URL did not contain OAuth state"};
        }
        const auto state_start = start + state_marker.size();
        const auto end = browser_.url_.find('&', state_start);
        const auto state = browser_.url_.substr(state_start, end - state_start);
        return std::string("http://127.0.0.1/callback?code=mock-code&state=") + state;
    }

private:
    const FakeBrowser& browser_;
};

}  // namespace

TEST(OAuthFlowTest, ValidStateProducesAReferenceToken) {
    const auto provider = ProviderRegistry::load_test_registry().find("twitch");
    ASSERT_TRUE(provider.has_value());
    FakeBrowser browser;
    FakeLoopback loopback(browser);

    const auto result = OAuthFlow{}.authorize(provider.value(), browser, loopback);

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value().bytes.size(), 9u);
}

TEST(OAuthFlowTest, StateMismatchIsRejected) {
    const auto provider = ProviderRegistry::load_test_registry().find("youtube");
    ASSERT_TRUE(provider.has_value());
    FakeBrowser browser;
    ASSERT_TRUE(browser.open("https://accounts.example/authorize?state=wrong").has_value());
    class WrongStateLoopback final : public LoopbackServer {
    public:
        Result<std::string> wait_for_redirect(std::chrono::seconds) override {
            return std::string("http://127.0.0.1/callback?code=mock-code&state=wrong");
        }
    } loopback;

    const auto result = OAuthFlow{}.authorize(provider.value(), browser, loopback);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
}

}  // namespace rabbitstudio
