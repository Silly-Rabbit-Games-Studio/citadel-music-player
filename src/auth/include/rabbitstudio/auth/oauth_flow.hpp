#pragma once

#include <chrono>
#include <string>
#include <string_view>

#include "rabbitstudio/auth/account_vault.hpp"
#include "rabbitstudio/platforms/provider.hpp"

namespace rabbitstudio {

class BrowserLauncher {
public:
    virtual ~BrowserLauncher() = default;
    virtual Result<void> open(std::string_view url) = 0;
};

class LoopbackServer {
public:
    virtual ~LoopbackServer() = default;
    virtual Result<std::string> wait_for_redirect(std::chrono::seconds timeout) = 0;
};

class OAuthFlow {
public:
    Result<SecureToken> authorize(const ProviderDescriptor& provider,
                                  BrowserLauncher& browser,
                                  LoopbackServer& loopback) const;
};

}  // namespace rabbitstudio
