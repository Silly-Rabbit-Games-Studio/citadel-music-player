#include "rabbitstudio/plugins/plugin_host.hpp"

#include "rabbitstudio/plugins/plugin_permissions.hpp"

namespace rabbitstudio {

Result<void> PluginHost::validate(const PluginManifest& manifest) {
    if (manifest.id.empty() || manifest.platform.empty() || manifest.memory_budget_mb == 0 ||
        manifest.cpu_budget_percent <= 0.0) {
        return Error{ErrorCode::InvalidArgument, "Plugin id, platform, and resource budgets are required"};
    }
    if (manifest.api_version != kHostApiVersion) {
        return Error{ErrorCode::Unsupported, "Plugin API version is incompatible"};
    }
    for (const auto capability : manifest.requested_capabilities) {
        if (!capability_allowed_by_default(capability)) {
            return Error{ErrorCode::PermissionDenied, "Plugin capability is denied by default"};
        }
    }
    return {};
}

Result<void> PluginHost::load(const PluginManifest& manifest) {
    auto validation = validate(manifest);
    if (!validation.has_value()) {
        return validation.error();
    }
    for (const auto& entry : entries_) {
        if (entry.manifest.id == manifest.id) {
            return Error{ErrorCode::InvalidArgument, "Plugin id is already loaded"};
        }
    }
    entries_.push_back(Entry{manifest, PluginState::Loaded, DisableReason::None});
    return {};
}

Result<void> PluginHost::record_crash(const PluginId& id) {
    return disable(id, DisableReason::Crashed);
}

Result<void> PluginHost::disable(const PluginId& id, DisableReason reason) {
    for (auto& entry : entries_) {
        if (entry.manifest.id == id) {
            entry.state = PluginState::Disabled;
            entry.reason = reason;
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Plugin was not loaded"};
}

PluginState PluginHost::state(const PluginId& id) const noexcept {
    for (const auto& entry : entries_) {
        if (entry.manifest.id == id) {
            return entry.state;
        }
    }
    return PluginState::Unloaded;
}

DisableReason PluginHost::disable_reason(const PluginId& id) const noexcept {
    for (const auto& entry : entries_) {
        if (entry.manifest.id == id) {
            return entry.reason;
        }
    }
    return DisableReason::None;
}

std::vector<PluginId> PluginHost::list_loaded() const {
    std::vector<PluginId> result;
    for (const auto& entry : entries_) {
        if (entry.state == PluginState::Loaded) {
            result.push_back(entry.manifest.id);
        }
    }
    return result;
}

}  // namespace rabbitstudio
