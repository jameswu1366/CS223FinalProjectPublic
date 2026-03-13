#pragma once

#include "common.h"
#include <rocksdb/db.h>

namespace cs223 {

class StorageEngine {
public:
    explicit StorageEngine(const std::string& db_path);
    ~StorageEngine();

    void insert(const std::string& key, const Record& value);
    RecordWithVersion read(const std::string& key) const;
    void write(const std::string& key, const Record& value);
    void apply_batch(const std::vector<std::pair<std::string, Record>>& writes);

    std::vector<std::string> all_keys() const;
    std::unordered_map<std::string, std::vector<std::string>> keys_by_prefix() const;

private:
    rocksdb::DB* db_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, uint64_t> versions_;
};

} // namespace cs223
