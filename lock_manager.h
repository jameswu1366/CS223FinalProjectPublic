#pragma once

#include "common.h"

namespace cs223 {

class LockManager {
public:
    bool try_acquire_all(uint64_t txn_id, const std::vector<std::string>& keys);
    void release_all(uint64_t txn_id, const std::vector<std::string>& keys);

private:
    std::mutex mutex_;
    std::unordered_map<std::string, uint64_t> owner_;
};

} // namespace cs223
