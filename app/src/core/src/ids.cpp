#include "rabbitstudio/core/ids.hpp"

#include <atomic>

namespace rabbitstudio::detail {

uint64_t next_id() noexcept {
    static std::atomic<uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace rabbitstudio::detail
