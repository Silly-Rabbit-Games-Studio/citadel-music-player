#include "rabbitstudio/auth/oauth_flow.hpp"

#include <atomic>

namespace rabbitstudio {
namespace {

std::string query_value(std::string_view url, std::string_view key) {
    const auto marker = std::string(key) + "=";
    const auto start = url.find(marker);
    if (start == std::string_view::npos) {
        return {};
    }
    const auto value_start = start + marker.size();
    const auto value_end = url.find('&', value_start);
    return std::string(url.substr(value_start, value_end == std::string_view::npos ? url.size() - value_start
                                                                                     : value_end - value_start));
}

}  // namespace

Result<SecureToken> OAuthFlow::authorize(const ProviderDescriptor& provider,
                                         BrowserLauncher& browser,
                                         LoopbackServer& loopback) const {
    if (provider.status != ProviderStatus::Active || provider.auth_mode != ProviderAuthMode::OAuthPkce ||
        provider.authorization_endpoint.empty()) {
        return Error{ErrorCode::Unsupported, "Provider does not have a verified OAuth connector"};
    }

    static std::atomic<std::uint64_t> next_state{1};
    const auto state = "rabbit-state-" + std::to_string(next_state.fetch_add(1));
    const auto url = provider.authorization_endpoint + "?redirect_uri=http://127.0.0.1/callback&state=" + state +
                     "&code_challenge=rabbit-reference-pkce";
    auto browser_result = browser.open(url);
    if (!browser_result.has_value()) {
        return browser_result.error();
    }
    auto redirect_result = loopback.wait_for_redirect(std::chrono::seconds{120});
    if (!redirect_result.has_value()) {
        return redirect_result.error();
    }

    const auto returned_state = query_value(redirect_result.value(), "state");
    const auto code = query_value(redirect_result.value(), "code");
    if (returned_state != state || code.empty()) {
        return Error{ErrorCode::PermissionDenied, "OAuth state validation failed"};
    }

    SecureToken token;
    token.bytes.assign(reinterpret_cast<const std::byte*>(code.data()),
                       reinterpret_cast<const std::byte*>(code.data() + code.size()));
    return token;
}

}  // namespace rabbitstudio
