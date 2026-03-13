#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace cs223 {

using FieldValue = std::variant<int64_t, std::string>;
using Record = std::unordered_map<std::string, FieldValue>;
using Clock = std::chrono::steady_clock;
using Micros = std::chrono::microseconds;

enum class Protocol { OCC, C2PL };


struct RecordWithVersion {   			//for validation use
    Record record;
    uint64_t version{0};
};

std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& s, char delim);
bool starts_with(const std::string& s, const std::string& prefix);
bool ends_with(const std::string& s, const std::string& suffix);
std::string to_upper(std::string s);
std::string field_value_to_string(const FieldValue& value);
int64_t field_value_to_int(const FieldValue& value);
//String -> Field Value
FieldValue parse_scalar(const std::string& token);
std::string serialize_record(const Record& record);
Record deserialize_record(const std::string& input);
std::string infer_placeholder_prefix(const std::string& placeholder);

class Backoff {
public:
    Backoff(int min_us = 100, int max_us = 5000);
    void snooze(std::mt19937& gen);
    void reset();
private:
    int current_us_;
    int min_us_;
    int max_us_;
};

} // namespace cs223
