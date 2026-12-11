#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

using PluginId = std::string;

enum class PluginCapability { Source, Filter, Output, ProviderTokens, FileUpload, Network };
enum class PluginState { Unloaded, Loaded, Disabled };
enum class DisableReason { None, Crashed, PermissionDenied, IncompatibleApi, ResourceBudgetExceeded };

struct PluginManifest {
    PluginId id;
    std::uint32_t api_version{1};
    std::string platform;
    std::vector<PluginCapability> requested_capabilities;
    std::size_t memory_budget_mb{0};
    double cpu_budget_percent{0.0};
};

class PluginHost {
public:
    static constexpr std::uint32_t kHostApiVersion = 1;

    static Result<void> validate(const PluginManifest& manifest);

    Result<void> load(const PluginManifest& manifest);
    Result<void> record_crash(const PluginId& id);
    Result<void> disable(const PluginId& id, DisableReason reason);

    PluginState state(const PluginId& id) const noexcept;
    DisableReason disable_reason(const PluginId& id) const noexcept;
    std::vector<PluginId> list_loaded() const;

private:
    struct Entry {
        PluginManifest manifest;
        PluginState state{PluginState::Unloaded};
        DisableReason reason{DisableReason::None};
    };

    std::vector<Entry> entries_;
};

}  // namespace rabbitstudio
