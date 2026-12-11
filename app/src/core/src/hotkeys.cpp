#include "rabbitstudio/core/hotkeys.hpp"

namespace rabbitstudio {

Result<void> HotkeyManager::bind(const Hotkey& hotkey, CommandId command) {
    if (hotkey.combination.empty()) {
        return Error{ErrorCode::InvalidArgument, "Hotkey combination must not be empty"};
    }
    for (const auto& binding : bindings_) {
        if (binding.active && binding.hotkey == hotkey) {
            return Error{ErrorCode::InvalidArgument, "Hotkey is already bound"};
        }
    }
    for (auto& binding : bindings_) {
        if (!binding.active) {
            binding.active = true;
            binding.hotkey = hotkey;
            binding.command = command;
            return {};
        }
    }
    return Error{ErrorCode::Internal, "Hotkey binding capacity is exhausted"};
}

Result<void> HotkeyManager::unbind(const Hotkey& hotkey) {
    for (auto& binding : bindings_) {
        if (binding.active && binding.hotkey == hotkey) {
            binding = Binding{};
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Hotkey is not bound"};
}

std::optional<CommandId> HotkeyManager::dispatch(const KeyEvent& event) const noexcept {
    for (const auto& binding : bindings_) {
        if (binding.active && binding.hotkey.combination == event.combination) {
            return binding.command;
        }
    }
    return std::nullopt;
}

}  // namespace rabbitstudio
