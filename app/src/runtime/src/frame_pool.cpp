#include "rabbitstudio/runtime/frame_pool.hpp"

#include <stdexcept>

namespace rabbitstudio {

FrameLease::~FrameLease() { release(); }

FrameLease::FrameLease(FrameLease&& other) noexcept
    : pool_(other.pool_), index_(other.index_), data_(other.data_), size_(other.size_) {
    other.pool_ = nullptr;
    other.data_ = nullptr;
    other.size_ = 0;
}

FrameLease& FrameLease::operator=(FrameLease&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    release();
    pool_ = other.pool_;
    index_ = other.index_;
    data_ = other.data_;
    size_ = other.size_;
    other.pool_ = nullptr;
    other.data_ = nullptr;
    other.size_ = 0;
    return *this;
}

std::span<std::byte> FrameLease::bytes() noexcept { return {data_, size_}; }
std::span<const std::byte> FrameLease::bytes() const noexcept { return {data_, size_}; }

void FrameLease::release() noexcept {
    if (pool_ != nullptr) {
        pool_->release(index_);
        pool_ = nullptr;
        data_ = nullptr;
        size_ = 0;
    }
}

FramePool::FramePool(std::size_t slot_count, std::size_t bytes_per_slot)
    : slot_count_(slot_count), bytes_per_slot_(bytes_per_slot), slots_(std::make_unique<Slot[]>(slot_count)) {
    if (slot_count == 0 || bytes_per_slot == 0) {
        throw std::invalid_argument("FramePool dimensions must be greater than zero");
    }
    for (std::size_t index = 0; index < slot_count; ++index) {
        slots_[index].storage.resize(bytes_per_slot);
    }
}

FrameLease FramePool::acquire() noexcept {
    for (std::size_t index = 0; index < slot_count_; ++index) {
        bool expected = false;
        if (slots_[index].in_use.compare_exchange_strong(
                expected, true, std::memory_order_acquire, std::memory_order_relaxed)) {
            auto& storage = slots_[index].storage;
            return FrameLease(this, index, storage.data(), storage.size());
        }
    }
    return {};
}

void FramePool::release(std::size_t index) noexcept {
    slots_[index].in_use.store(false, std::memory_order_release);
}

}  // namespace rabbitstudio
