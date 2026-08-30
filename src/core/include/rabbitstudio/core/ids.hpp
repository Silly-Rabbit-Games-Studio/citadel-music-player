#pragma once

#include <cstdint>
#include <functional>

namespace rabbitstudio {

namespace detail {
uint64_t next_id() noexcept;
}

template <typename Tag>
class StrongId {
public:
    constexpr StrongId() noexcept = default;
    explicit constexpr StrongId(uint64_t value) noexcept : value_(value) {}

    static StrongId generate() noexcept { return StrongId(detail::next_id()); }

    constexpr uint64_t value() const noexcept { return value_; }

    friend constexpr bool operator==(StrongId, StrongId) noexcept = default;

private:
    uint64_t value_{0};
};

struct SourceTag;
struct AudioSourceTag;
struct FilterTag;
struct SceneTag;
struct ProfileTag;
struct OutputTag;

using SourceId = StrongId<SourceTag>;
using AudioSourceId = StrongId<AudioSourceTag>;
using FilterId = StrongId<FilterTag>;
using SceneId = StrongId<SceneTag>;
using ProfileId = StrongId<ProfileTag>;
using OutputId = StrongId<OutputTag>;

}  // namespace rabbitstudio

template <typename Tag>
struct std::hash<rabbitstudio::StrongId<Tag>> {
    size_t operator()(rabbitstudio::StrongId<Tag> id) const noexcept {
        return std::hash<uint64_t>{}(id.value());
    }
};
