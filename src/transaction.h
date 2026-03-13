#pragma once

#include "lock_manager.h"
#include "workload.h"
#include <atomic>
#include <memory>

namespace cs223 {

struct TxnStats {
    std::atomic<uint64_t> committed{0};
    std::atomic<uint64_t> retries{0};
    std::atomic<uint64_t> failed_validations{0};
    std::atomic<uint64_t> lock_failures{0};
    std::atomic<uint64_t> total_response_us{0};
    std::mutex lat_mutex;
    std::vector<uint64_t> response_times_us;
};

struct RunConfig {
    Protocol protocol{Protocol::OCC};
    size_t threads{4};
    size_t transactions_per_thread{1000};
};

class TransactionManager {
public:
    explicit TransactionManager(StorageEngine& storage);

    std::shared_ptr<TxnStats> run(const WorkloadSampler& sampler, const RunConfig& config);

private:
    struct TxnContext {
        std::unordered_map<std::string, std::string> vars_to_keys;
        std::unordered_map<std::string, Record> local_records;
        std::unordered_map<std::string, FieldValue> scalar_vars;
        std::unordered_map<std::string, uint64_t> read_versions;
        std::unordered_map<std::string, Record> write_buffer;
    };

    bool execute_occ(uint64_t txn_id, const TxnInstance& instance, std::mt19937& gen, TxnStats& stats);
    bool execute_c2pl(uint64_t txn_id, const TxnInstance& instance, std::mt19937& gen, TxnStats& stats);
    void interpret(const TxnInstance& instance, TxnContext& ctx);
    FieldValue eval_token(const std::string& token, const TxnContext& ctx) const;

    StorageEngine& storage_;
    LockManager lock_manager_;
    std::mutex occ_validation_mutex_;
    std::atomic<uint64_t> next_txn_id_{1};
};

} // namespace cs223
