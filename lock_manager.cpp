#include "lock_manager.h"

namespace cs223 {

bool LockManager::try_acquire_all(uint64_t txn_id, const std::vector<std::string>& keys) {
    std::lock_guard<std::mutex> lk(mutex_);
    for (const auto& key : keys) {
        auto it = owner_.find(key);
        if (it != owner_.end() && it->second != txn_id) return false;
    }
    for (const auto& key : keys) owner_[key] = txn_id;
    return true;
}

void LockManager::release_all(uint64_t txn_id, const std::vector<std::string>& keys) {
    std::lock_guard<std::mutex> lk(mutex_);
    for (const auto& key : keys) {
        auto it = owner_.find(key);
        if (it != owner_.end() && it->second == txn_id) owner_.erase(it);
    }
}

} // namespace cs223
