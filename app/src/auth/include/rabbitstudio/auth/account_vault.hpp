#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "rabbitstudio/core/result.hpp"

namespace rabbitstudio {

using AccountId = std::string;

struct SecureToken {
    std::vector<std::byte> bytes;
};

class AccountVault {
public:
    static AccountVault in_memory_for_tests();

    Result<void> store(const AccountId& account_id, const SecureToken& token);
    Result<SecureToken> load(const AccountId& account_id) const;
    Result<void> remove(const AccountId& account_id);
    std::vector<AccountId> list_accounts() const;

private:
    struct Entry {
        AccountId account_id;
        SecureToken token;
    };

    std::vector<Entry> entries_;
};

std::string redact_token(const SecureToken& token);

}  // namespace rabbitstudio
