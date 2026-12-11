#pragma once

#include <string>
#include <vector>

#include "rabbitstudio/platforms/provider_registry.hpp"

namespace rabbitstudio {

struct ProviderVerification {
    std::string id;
    ProviderStatus recorded_status{ProviderStatus::Unverified};
    bool requires_review{true};
    std::string detail;
};

class ProviderRegistryVerifier {
public:
    static std::vector<ProviderVerification> verify_current(const ProviderRegistry& registry);
};

}  // namespace rabbitstudio
