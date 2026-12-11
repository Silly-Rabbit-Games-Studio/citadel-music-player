#pragma once

#include <string_view>
#include <vector>

#include "rabbitstudio/core/result.hpp"
#include "rabbitstudio/platforms/provider.hpp"

namespace rabbitstudio {

class ProviderRegistry {
public:
    static ProviderRegistry load_test_registry();

    Result<ProviderDescriptor> find(std::string_view id) const;
    const std::vector<ProviderDescriptor>& providers() const noexcept { return providers_; }

private:
    std::vector<ProviderDescriptor> providers_;
};

}  // namespace rabbitstudio
