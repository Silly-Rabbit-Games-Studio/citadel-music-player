#pragma once

#include <array>
#include <optional>
#include <string>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

enum class CommandId { StartRecording, StopRecording, StartStreaming, StopStreaming, SaveReplay };

struct Hotkey {
    std::string combination;
    friend bool operator==(const Hotkey&, const Hotkey&) = default;
};

struct KeyEvent {
    std::string combination;
};

class HotkeyManager {
public:
    static constexpr std::size_t kMaxBindings = 32;

    Result<void> bind(const Hotkey& hotkey, CommandId command);
    Result<void> unbind(const Hotkey& hotkey);
    std::optional<CommandId> dispatch(const KeyEvent& event) const noexcept;

private:
    struct Binding {
        bool active{false};
        Hotkey hotkey;
        CommandId command{CommandId::StartRecording};
    };

    std::array<Binding, kMaxBindings> bindings_{};
};

}  // namespace rabbitstudio
