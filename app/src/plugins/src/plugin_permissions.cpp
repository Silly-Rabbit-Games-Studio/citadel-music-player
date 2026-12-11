#include "rabbitstudio/plugins/plugin_permissions.hpp"

namespace rabbitstudio {

bool capability_allowed_by_default(PluginCapability capability) noexcept {
    switch (capability) {
        case PluginCapability::Source:
        case PluginCapability::Filter:
        case PluginCapability::Output:
            return true;
        case PluginCapability::ProviderTokens:
        case PluginCapability::FileUpload:
        case PluginCapability::Network:
            return false;
    }
    return false;
}

}  // namespace rabbitstudio
