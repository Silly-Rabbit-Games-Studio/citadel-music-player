#include "rabbitstudio/release/provider_verifier.hpp"

namespace rabbitstudio {

std::vector<ProviderVerification> ProviderRegistryVerifier::verify_current(const ProviderRegistry& registry) {
    std::vector<ProviderVerification> result;
    result.reserve(registry.providers().size());
    for (const auto& provider : registry.providers()) {
        result.push_back(ProviderVerification{provider.id, provider.status, true,
                                              "Recheck canonical URL, authorization, start/stop, and revocation before release"});
    }
    return result;
}

}  // namespace rabbitstudio
