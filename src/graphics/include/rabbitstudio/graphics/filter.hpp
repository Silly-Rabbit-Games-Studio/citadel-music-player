#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "rabbitstudio/core/ids.hpp"
#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

struct GpuTexture {
    std::uint32_t width{0};
    std::uint32_t height{0};
    static constexpr std::size_t kMaxAppliedFilters = 16;
    std::array<FilterId, kMaxAppliedFilters> applied_filters{};
    std::size_t applied_filter_count{0};
};

struct FilterDescriptor {
    FilterId id;
    std::string name;
    bool cpu_heavy{false};
    float relative_cost{0.0F};
};

class FilterChain {
public:
    static constexpr std::size_t kMaxFilters = 16;

    Result<void> append(const FilterDescriptor& filter);
    Result<void> remove(FilterId id);
    Result<GpuTexture> process(GpuTexture texture) const;

private:
    std::array<FilterDescriptor, kMaxFilters> filters_{};
    std::size_t size_{0};
};

}  // namespace rabbitstudio
