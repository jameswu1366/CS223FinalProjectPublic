#include "transaction.h"

namespace cs223 {

TransactionManager::TransactionManager(StorageEngine& storage) : storage_(storage) {}

FieldValue TransactionManager::eval_token(const std::string& token, const TxnContext& ctx) const {
    auto t = trim(token);
    auto lb = t.find("[\"");
    auto rb = t.find("\"]");
    if (lb != std::string::npos && rb != std::string::npos) {
        auto var = t.substr(0, lb);
        auto field = t.substr(lb + 2, rb - (lb + 2));
        return ctx.local_records.at(var).at(field);
    }
    if (!t.empty() && (std::isdigit(static_cast<unsigned char>(t[0])) || t[0] == '-' || t[0] == '"')) {
        return parse_scalar(t);
    }
    auto scalar_it = ctx.scalar_vars.find(t);
    if (scalar_it != ctx.scalar_vars.end()) return scalar_it->second;
    auto input_it = ctx.vars_to_keys.find(t);
    if (input_it != ctx.vars_to_keys.end()) return input_it->second;
    if (ctx.local_records.find(t) != ctx.local_records.end()) {
        throw std::runtime_error("Cannot use full record variable as scalar token: " + t);
    }
    return parse_scalar(t);
}

void TransactionManager::interpret(const TxnInstance& instance, TxnContext& ctx) {
    for (const auto& [k, v] : instance.input_bindings) ctx.vars_to_keys[k] = v;

    for (const auto& op : instance.templ->operations) {
        if (op.type == Operation::Type::READ) {
            auto key = ctx.vars_to_keys.at(op.key_expr);
            auto rwv = storage_.read(key);
            ctx.vars_to_keys[op.target_var] = key;
            ctx.local_records[op.target_var] = rwv.record;
            ctx.read_versions.emplace(key, rwv.version);
        } else if (op.type == Operation::Type::ASSIGN) {
            auto val1 = eval_token(op.assignment.op1, ctx);
            FieldValue out = val1;
            if (op.assignment.op != 0) {
                auto val2 = eval_token(op.assignment.op2, ctx);
                int64_t lhs = field_value_to_int(val1);
                int64_t rhs = field_value_to_int(val2);
                out = (op.assignment.op == '+') ? lhs + rhs : lhs - rhs;
            }
            if (op.assignment.lhs_is_field) {
                ctx.local_records[op.assignment.lhs][op.assignment.field] = out;
            } else {
                ctx.scalar_vars[op.assignment.lhs] = out;
            }
        } else if (op.type == Operation::Type::WRITE_VAR_RECORD) {
            auto key = ctx.vars_to_keys.at(op.key_expr);
            ctx.write_buffer[key] = ctx.local_records.at(op.target_var);
        }
    }
}

bool TransactionManager::execute_occ(uint64_t, const TxnInstance& instance, std::mt19937&, TxnStats& stats) {
    TxnContext ctx;
    interpret(instance, ctx);

    std::lock_guard<std::mutex> vlock(occ_validation_mutex_);
    for (const auto& [key, version_at_read] : ctx.read_versions) {
        auto latest = storage_.read(key);
        if (latest.version != version_at_read) {
            stats.failed_validations.fetch_add(1);
            return false;
        }
    }

    std::vector<std::pair<std::string, Record>> writes;
    writes.reserve(ctx.write_buffer.size());
    for (const auto& [key, value] : ctx.write_buffer) writes.push_back({key, value});
    if (!writes.empty()) storage_.apply_batch(writes);
    return true;
}

bool TransactionManager::execute_c2pl(uint64_t txn_id, const TxnInstance& instance, std::mt19937&, TxnStats& stats) {
    if (!lock_manager_.try_acquire_all(txn_id, instance.access_keys)) {
        stats.lock_failures.fetch_add(1);
        return false;
    }

    try {
        TxnContext ctx;
        interpret(instance, ctx);
        std::vector<std::pair<std::string, Record>> writes;
        writes.reserve(ctx.write_buffer.size());
        for (const auto& [key, value] : ctx.write_buffer) writes.push_back({key, value});
        if (!writes.empty()) storage_.apply_batch(writes);
    } catch (...) {
        lock_manager_.release_all(txn_id, instance.access_keys);
        throw;
    }
    lock_manager_.release_all(txn_id, instance.access_keys);
    return true;
}

std::shared_ptr<TxnStats> TransactionManager::run(const WorkloadSampler& sampler, const RunConfig& config) {
    auto stats = std::make_shared<TxnStats>();
    std::vector<std::thread> workers;
    workers.reserve(config.threads);

    for (size_t tid = 0; tid < config.threads; ++tid) {
        workers.emplace_back([&, tid]() {
            std::mt19937 gen(static_cast<uint32_t>(std::random_device{}()) ^ static_cast<uint32_t>(tid * 7919));
            Backoff backoff;
            for (size_t i = 0; i < config.transactions_per_thread; ++i) {
                bool committed = false;
                auto start = Clock::now();
                while (!committed) {
                    auto txn_id = next_txn_id_.fetch_add(1);
                    auto instance = sampler.sample(gen);
                    committed = (config.protocol == Protocol::OCC)
                        ? execute_occ(txn_id, instance, gen, *stats)
                        : execute_c2pl(txn_id, instance, gen, *stats);
                    if (!committed) {
                        stats->retries.fetch_add(1);
                        backoff.snooze(gen);
                    } else {
                        backoff.reset();
                    }
                }
                auto us = std::chrono::duration_cast<Micros>(Clock::now() - start).count();
                stats->committed.fetch_add(1);
                stats->total_response_us.fetch_add(static_cast<uint64_t>(us));
                std::lock_guard<std::mutex> lk(stats->lat_mutex);
                stats->response_times_us.push_back(static_cast<uint64_t>(us));
            }
        });
    }
    for (auto& t : workers) t.join();
    return stats;
}

} // namespace cs223
