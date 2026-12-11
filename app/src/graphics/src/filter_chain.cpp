#include "rabbitstudio/graphics/filter.hpp"

namespace rabbitstudio {

Result<void> FilterChain::append(const FilterDescriptor& filter) {
    if (filter.id == FilterId{} || filter.name.empty() || filter.relative_cost < 0.0F) {
        return Error{ErrorCode::InvalidArgument, "Filter id, name, and cost must be valid"};
    }
    for (std::size_t index = 0; index < size_; ++index) {
        if (filters_[index].id == filter.id) {
            return Error{ErrorCode::InvalidArgument, "Filter id is already in the chain"};
        }
    }
    if (size_ == kMaxFilters) {
        return Error{ErrorCode::Internal, "Filter chain capacity is exhausted"};
    }
    filters_[size_] = filter;
    ++size_;
    return {};
}

Result<void> FilterChain::remove(FilterId id) {
    for (std::size_t index = 0; index < size_; ++index) {
        if (filters_[index].id == id) {
            for (std::size_t move = index + 1; move < size_; ++move) {
                filters_[move - 1] = filters_[move];
            }
            filters_[size_ - 1] = FilterDescriptor{};
            --size_;
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Filter id is not in the chain"};
}

Result<GpuTexture> FilterChain::process(GpuTexture texture) const {
    if (texture.width == 0 || texture.height == 0) {
        return Error{ErrorCode::InvalidArgument, "GPU texture dimensions must be positive"};
    }
    if (texture.applied_filter_count + size_ > GpuTexture::kMaxAppliedFilters) {
        return Error{ErrorCode::Internal, "GPU texture filter trace capacity is exhausted"};
    }
    for (std::size_t index = 0; index < size_; ++index) {
        texture.applied_filters[texture.applied_filter_count] = filters_[index].id;
        ++texture.applied_filter_count;
    }
    return texture;
}

}  // namespace rabbitstudio
