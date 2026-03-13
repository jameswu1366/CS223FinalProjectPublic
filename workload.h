#pragma once

#include "parser.h"
#include "storage.h"

namespace cs223 {

struct TxnInstance {
    const TransactionTemplate* templ{nullptr};
    std::unordered_map<std::string, std::string> input_bindings;
    std::vector<std::string> access_keys;
};

class WorkloadSampler {
public:
    WorkloadSampler(const WorkloadProgram& program,
                    const StorageEngine& storage,
                    double hot_probability,
                    size_t hotset_size);

    TxnInstance sample(std::mt19937& gen) const;

private:
    std::string choose_key_for_placeholder(const std::string& placeholder, std::mt19937& gen) const;

    const WorkloadProgram& program_;
    std::unordered_map<std::string, std::vector<std::string>> key_groups_;
    std::unordered_map<std::string, std::vector<std::string>> hot_groups_;
    double hot_probability_;
};

} // namespace cs223
