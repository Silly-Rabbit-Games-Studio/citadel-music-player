#pragma once

#include <array>
#include <cstddef>

#include "rabbitstudio/core/result.hpp"
#include "rabbitstudio/project/model.hpp"

namespace rabbitstudio {

class ProfileManager {
public:
    static constexpr std::size_t kMaxProfiles = 16;

    Result<void> save(Profile profile);
    Result<void> activate(ProfileId id);
    const Profile* active() const noexcept;

private:
    struct Entry {
        bool active{false};
        Profile profile{};
    };

    std::array<Entry, kMaxProfiles> profiles_{};
    ProfileId active_id_{};
};

}  // namespace rabbitstudio
