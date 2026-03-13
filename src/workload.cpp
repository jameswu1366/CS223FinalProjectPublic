#include "workload.h"

namespace cs223 {

WorkloadSampler::WorkloadSampler(const WorkloadProgram& program,
                                 const StorageEngine& storage,
                                 double hot_probability,
                                 size_t hotset_size)
    : program_(program), key_groups_(storage.keys_by_prefix()), hot_probability_(hot_probability) {
    for (auto& [prefix, keys] : key_groups_) {
        auto hot_n = std::min(hotset_size, keys.size());
        hot_groups_[prefix] = std::vector<std::string>(keys.begin(), keys.begin() + hot_n);
    }
}

std::string WorkloadSampler::choose_key_for_placeholder(const std::string& placeholder, std::mt19937& gen) const {
    auto prefix = infer_placeholder_prefix(placeholder);
    auto group_it = key_groups_.find(prefix);
    if (group_it == key_groups_.end() || group_it->second.empty()) {
        group_it = key_groups_.find("");
        if (group_it == key_groups_.end() || group_it->second.empty()) {
            throw std::runtime_error("No keys available for placeholder: " + placeholder);
        }
    }

    const auto& all = group_it->second;
    const auto hot_it = hot_groups_.find(group_it->first);
    bool use_hot = false;
    if (hot_it != hot_groups_.end() && !hot_it->second.empty()) {
        std::bernoulli_distribution bern(hot_probability_);
        use_hot = bern(gen);
    }
    const auto& pool = (use_hot ? hot_it->second : all);
    std::uniform_int_distribution<size_t> dist(0, pool.size() - 1);
    return pool[dist(gen)];
}

TxnInstance WorkloadSampler::sample(std::mt19937& gen) const {
    std::uniform_int_distribution<size_t> txdist(0, program_.transactions.size() - 1);
    const auto& templ = program_.transactions[txdist(gen)];

    TxnInstance instance;
    instance.templ = &templ;
    std::set<std::string> unique_keys;

    for (const auto& input : templ.inputs) {
        auto key = choose_key_for_placeholder(input, gen);
        instance.input_bindings[input] = key;
        unique_keys.insert(key);
    }
    instance.access_keys.assign(unique_keys.begin(), unique_keys.end());
    return instance;
}

} // namespace cs223
