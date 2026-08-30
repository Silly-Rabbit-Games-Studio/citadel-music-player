#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace rabbitstudio {

class FramePool;

class FrameLease {
public:
    FrameLease() noexcept = default;
    ~FrameLease();

    FrameLease(const FrameLease&) = delete;
    FrameLease& operator=(const FrameLease&) = delete;
    FrameLease(FrameLease&& other) noexcept;
    FrameLease& operator=(FrameLease&& other) noexcept;

    bool valid() const noexcept { return pool_ != nullptr; }
    std::span<std::byte> bytes() noexcept;
    std::span<const std::byte> bytes() const noexcept;

private:
    friend class FramePool;
    FrameLease(FramePool* pool, std::size_t index, std::byte* data, std::size_t size) noexcept
        : pool_(pool), index_(index), data_(data), size_(size) {}

    void release() noexcept;

    FramePool* pool_{nullptr};
    std::size_t index_{0};
    std::byte* data_{nullptr};
    std::size_t size_{0};
};

class FramePool {
public:
    FramePool(std::size_t slot_count, std::size_t bytes_per_slot);
    ~FramePool() = default;

    FramePool(const FramePool&) = delete;
    FramePool& operator=(const FramePool&) = delete;

    FrameLease acquire() noexcept;
    std::size_t capacity() const noexcept { return slot_count_; }
    std::size_t bytes_per_slot() const noexcept { return bytes_per_slot_; }

private:
    friend class FrameLease;

    struct Slot {
        Slot() = default;
        explicit Slot(std::size_t bytes) : storage(bytes) {}
        std::vector<std::byte> storage;
        std::atomic<bool> in_use{false};
    };

    void release(std::size_t index) noexcept;

    std::size_t slot_count_{0};
    std::size_t bytes_per_slot_{0};
    std::unique_ptr<Slot[]> slots_;
};

}  // namespace rabbitstudio
