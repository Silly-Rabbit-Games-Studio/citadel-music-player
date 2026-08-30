#include "rabbitstudio/ui/profile_manager.hpp"

#include "rabbitstudio/ui/studio_window.hpp"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace rabbitstudio {

Result<void> ProfileManager::save(Profile profile) {
    if (profile.id == ProfileId{} || profile.name.empty()) {
        return Error{ErrorCode::InvalidArgument, "Profile id and name must be valid"};
    }
    for (auto& entry : profiles_) {
        if (entry.active && entry.profile.id == profile.id) {
            entry.profile = std::move(profile);
            return {};
        }
    }
    for (auto& entry : profiles_) {
        if (!entry.active) {
            entry.active = true;
            entry.profile = std::move(profile);
            if (active_id_ == ProfileId{}) {
                active_id_ = entry.profile.id;
            }
            return {};
        }
    }
    return Error{ErrorCode::Internal, "Profile capacity is exhausted"};
}

Result<void> ProfileManager::activate(ProfileId id) {
    for (const auto& entry : profiles_) {
        if (entry.active && entry.profile.id == id) {
            active_id_ = id;
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Profile was not found"};
}

const Profile* ProfileManager::active() const noexcept {
    for (const auto& entry : profiles_) {
        if (entry.active && entry.profile.id == active_id_) {
            return &entry.profile;
        }
    }
    return nullptr;
}

QWidget* create_profile_panel(StudioController&, QWidget* parent) {
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    layout->addWidget(new QLabel("Profiles", panel));
    layout->addWidget(new QLabel("Low CPU / High Quality", panel));
    return panel;
}

}  // namespace rabbitstudio
