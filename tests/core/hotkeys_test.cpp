#include <gtest/gtest.h>

#include "rabbitstudio/core/hotkeys.hpp"

namespace rabbitstudio {

TEST(HotkeysTest, ConflictingBindingsAreRejected) {
    HotkeyManager manager;
    ASSERT_TRUE(manager.bind(Hotkey{"Ctrl+Shift+R"}, CommandId::StartRecording).has_value());

    EXPECT_FALSE(manager.bind(Hotkey{"Ctrl+Shift+R"}, CommandId::StartStreaming).has_value());
}

TEST(HotkeysTest, DispatchReturnsTheBoundCommand) {
    HotkeyManager manager;
    ASSERT_TRUE(manager.bind(Hotkey{"Ctrl+Shift+S"}, CommandId::StartStreaming).has_value());

    const auto command = manager.dispatch(KeyEvent{"Ctrl+Shift+S"});

    ASSERT_TRUE(command.has_value());
    EXPECT_EQ(command.value(), CommandId::StartStreaming);
}

TEST(HotkeysTest, UnbindRemovesTheCommand) {
    HotkeyManager manager;
    ASSERT_TRUE(manager.bind(Hotkey{"F9"}, CommandId::StartRecording).has_value());
    ASSERT_TRUE(manager.unbind(Hotkey{"F9"}).has_value());

    EXPECT_FALSE(manager.dispatch(KeyEvent{"F9"}).has_value());
}

}  // namespace rabbitstudio
