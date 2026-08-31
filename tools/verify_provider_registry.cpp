#include <iostream>

#include "rabbitstudio/platforms/provider_registry.hpp"
#include "rabbitstudio/release/provider_verifier.hpp"

int main() {
    const auto registry = rabbitstudio::ProviderRegistry::load_test_registry();
    for (const auto& provider : rabbitstudio::ProviderRegistryVerifier::verify_current(registry)) {
        std::cout << provider.id << ": review-required: " << provider.detail << '\n';
    }
    return 0;
}
