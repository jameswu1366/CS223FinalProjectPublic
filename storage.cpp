#include "storage.h"
#include <rocksdb/options.h>
#include <rocksdb/write_batch.h>

namespace cs223 {

StorageEngine::StorageEngine(const std::string& db_path) : db_(nullptr) {
    rocksdb::Options options;
    options.create_if_missing = true;
    options.error_if_exists = true;
    auto status = rocksdb::DB::Open(options, db_path, &db_);
    if (!status.ok()) {
        throw std::runtime_error("Failed to open RocksDB at " + db_path + ": " + status.ToString());
    }
}

StorageEngine::~StorageEngine() {
    delete db_;
}

void StorageEngine::insert(const std::string& key, const Record& value) {
    std::lock_guard<std::mutex> lk(mutex_);
    std::string existing;
    auto get_status = db_->Get(rocksdb::ReadOptions(), key, &existing);
    if (get_status.ok()) throw std::runtime_error("Duplicate key on insert: " + key);
    auto status = db_->Put(rocksdb::WriteOptions(), key, serialize_record(value));
    if (!status.ok()) throw std::runtime_error("Insert failed for key " + key + ": " + status.ToString());
    versions_[key] = 0;
}

RecordWithVersion StorageEngine::read(const std::string& key) const {
    std::lock_guard<std::mutex> lk(mutex_);
    std::string value;
    auto status = db_->Get(rocksdb::ReadOptions(), key, &value);
    if (!status.ok()) throw std::runtime_error("Read failed for key " + key + ": " + status.ToString());
    auto it = versions_.find(key);
    uint64_t version = (it == versions_.end() ? 0 : it->second);
    return {deserialize_record(value), version};
}

void StorageEngine::write(const std::string& key, const Record& value) {
    apply_batch({{key, value}});
}

void StorageEngine::apply_batch(const std::vector<std::pair<std::string, Record>>& writes) {
    std::lock_guard<std::mutex> lk(mutex_);
    rocksdb::WriteBatch batch;
    for (const auto& [key, value] : writes) {
        batch.Put(key, serialize_record(value));
    }
    auto status = db_->Write(rocksdb::WriteOptions(), &batch);
    if (!status.ok()) throw std::runtime_error("Batch write failed: " + status.ToString());
    for (const auto& [key, _] : writes) versions_[key]++;
}

std::vector<std::string> StorageEngine::all_keys() const {
    std::lock_guard<std::mutex> lk(mutex_);
    std::vector<std::string> keys;
    std::unique_ptr<rocksdb::Iterator> it(db_->NewIterator(rocksdb::ReadOptions()));
    for (it->SeekToFirst(); it->Valid(); it->Next()) {
        keys.push_back(it->key().ToString());
    }
    return keys;
}

std::unordered_map<std::string, std::vector<std::string>> StorageEngine::keys_by_prefix() const {
    auto keys = all_keys();
    std::unordered_map<std::string, std::vector<std::string>> grouped;
    for (const auto& key : keys) {
        auto pos = key.find('_');
        std::string prefix = (pos == std::string::npos) ? "" : key.substr(0, pos);
        grouped[prefix].push_back(key);
        grouped[""] .push_back(key);
    }
    return grouped;
}

} // namespace cs223
