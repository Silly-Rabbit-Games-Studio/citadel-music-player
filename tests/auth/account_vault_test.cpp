#include <gtest/gtest.h>

#include "rabbitstudio/auth/account_vault.hpp"

namespace rabbitstudio {

TEST(AccountVaultTest, StoresLoadsListsAndRemovesTokens) {
    AccountVault vault = AccountVault::in_memory_for_tests();
    const SecureToken token{{std::byte{0x01}, std::byte{0x02}, std::byte{0x03}}};

    ASSERT_TRUE(vault.store("twitch-account", token).has_value());
    const auto loaded = vault.load("twitch-account");
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded.value().bytes, token.bytes);
    EXPECT_EQ(vault.list_accounts().size(), 1u);
    ASSERT_TRUE(vault.remove("twitch-account").has_value());
    EXPECT_FALSE(vault.load("twitch-account").has_value());
}

TEST(AccountVaultTest, DoesNotExposeTokenBytesInRedactedDiagnostics) {
    const SecureToken token{{std::byte{0xde}, std::byte{0xad}, std::byte{0xbe}, std::byte{0xef}}};

    const auto diagnostic = redact_token(token);

    EXPECT_EQ(diagnostic, "<secure token: 4 bytes>");
    EXPECT_EQ(diagnostic.find("deadbeef"), std::string::npos);
}

}  // namespace rabbitstudio
