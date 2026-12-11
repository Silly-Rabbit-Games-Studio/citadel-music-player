#pragma once

#include <string>
#include <vector>

namespace rabbitstudio {

enum class ProviderStatus { Active, Unverified, Retired, Closed };
enum class ProviderAuthMode { OAuthPkce, StreamKey, ManualReview };

struct ProviderDescriptor {
    std::string id;
    std::string display_name;
    std::string canonical_url;
    ProviderStatus status{ProviderStatus::Unverified};
    ProviderAuthMode auth_mode{ProviderAuthMode::ManualReview};
    std::string authorization_endpoint;
    std::vector<std::string> capabilities;
};

}  // namespace rabbitstudio
