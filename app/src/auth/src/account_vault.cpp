#include "rabbitstudio/auth/account_vault.hpp"

#include <string>

namespace rabbitstudio {

AccountVault AccountVault::in_memory_for_tests() {
    return AccountVault{};
}

Result<void> AccountVault::store(const AccountId& account_id, const SecureToken& token) {
    if (account_id.empty() || token.bytes.empty()) {
        return Error{ErrorCode::InvalidArgument, "Account id and secure token must not be empty"};
    }
    for (auto& entry : entries_) {
        if (entry.account_id == account_id) {
            entry.token = token;
            return {};
        }
    }
    entries_.push_back(Entry{account_id, token});
    return {};
}

Result<SecureToken> AccountVault::load(const AccountId& account_id) const {
    for (const auto& entry : entries_) {
        if (entry.account_id == account_id) {
            return entry.token;
        }
    }
    return Error{ErrorCode::NotFound, "Account was not found in the vault"};
}

Result<void> AccountVault::remove(const AccountId& account_id) {
    for (auto iterator = entries_.begin(); iterator != entries_.end(); ++iterator) {
        if (iterator->account_id == account_id) {
            entries_.erase(iterator);
            return {};
        }
    }
    return Error{ErrorCode::NotFound, "Account was not found in the vault"};
}

std::vector<AccountId> AccountVault::list_accounts() const {
    std::vector<AccountId> result;
    result.reserve(entries_.size());
    for (const auto& entry : entries_) {
        result.push_back(entry.account_id);
    }
    return result;
}

std::string redact_token(const SecureToken& token) {
    return "<secure token: " + std::to_string(token.bytes.size()) + " bytes>";
}

}  // namespace rabbitstudio
