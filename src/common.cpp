#include "common.h"

namespace cs223 {

std::string trim(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, delim)) out.push_back(trim(item));
    return out;
}

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.rfind(prefix, 0) == 0;
}

bool ends_with(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string to_upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::toupper(c); });
    return s;
}

std::string field_value_to_string(const FieldValue& value) {
    if (std::holds_alternative<int64_t>(value)) return std::to_string(std::get<int64_t>(value));
    return std::get<std::string>(value);
}

int64_t field_value_to_int(const FieldValue& value) {
    if (std::holds_alternative<int64_t>(value)) return std::get<int64_t>(value);
    return std::stoll(std::get<std::string>(value));
}

FieldValue parse_scalar(const std::string& token) {
    std::string t = trim(token);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"') {
        return t.substr(1, t.size() - 2);
    }
    bool numeric = !t.empty() && (std::isdigit(static_cast<unsigned char>(t[0])) || t[0] == '-');
    if (numeric) {
        for (size_t i = 1; i < t.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(t[i]))) {
                numeric = false;
                break;
            }
        }
    }
    if (numeric) return static_cast<int64_t>(std::stoll(t));
    return t;
}

std::string serialize_record(const Record& record) {
    std::vector<std::string> fields;
    fields.reserve(record.size());
    for (const auto& [k, v] : record) {
        std::ostringstream os;
        os << k << ':';
        if (std::holds_alternative<int64_t>(v)) {
            os << std::get<int64_t>(v);
        } else {
            os << '"' << std::get<std::string>(v) << '"';
        }
        fields.push_back(os.str());
    }
    std::sort(fields.begin(), fields.end());
    std::ostringstream out;
    out << '{';
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i) out << ',';
        out << fields[i];
    }
    out << '}';
    return out.str();
}

Record deserialize_record(const std::string& input) {
    std::string s = trim(input);
    if (s.empty()) return {};
    if (s.front() != '{' || s.back() != '}') {
        throw std::runtime_error("Malformed record string: " + s);
    }
    s = s.substr(1, s.size() - 2);
    Record r;
    std::string current;
    bool in_quotes = false;
    std::vector<std::string> parts;
    for (char c : s) {
        if (c == '"') in_quotes = !in_quotes;
        if (c == ',' && !in_quotes) {
            parts.push_back(trim(current));
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) parts.push_back(trim(current));
    for (const auto& part : parts) {
        if (part.empty()) continue;
        auto pos = part.find(':');
        if (pos == std::string::npos) throw std::runtime_error("Malformed field in record: " + part);
        std::string key = trim(part.substr(0, pos));
        std::string value = trim(part.substr(pos + 1));
        r[key] = parse_scalar(value);
    }
    return r;
}

std::string infer_placeholder_prefix(const std::string& placeholder) {
    auto upper = to_upper(placeholder);
    auto parts = split(upper, '_');
    if (parts.empty()) return "";
    if (parts[0] == "FROM" || parts[0] == "TO") return "";
    if (parts.size() >= 2 && parts[1] == "KEY") return parts[0];
    if (parts[0] == "KEY") return "";
    return parts[0];
}

Backoff::Backoff(int min_us, int max_us)
    : current_us_(min_us), min_us_(min_us), max_us_(max_us) {}

void Backoff::snooze(std::mt19937& gen) {
    std::uniform_int_distribution<int> dist(min_us_, current_us_);
    std::this_thread::sleep_for(std::chrono::microseconds(dist(gen)));
    current_us_ = std::min(max_us_, current_us_ * 2);
}

void Backoff::reset() {
    current_us_ = min_us_;
}

} // namespace cs223
