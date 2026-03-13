#include "parser.h"
#include <fstream>

namespace cs223 {

static std::vector<std::string> read_nonempty_lines(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open file: " + path);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

InitialDataset parse_initial_data_file(const std::string& path) {
    auto lines = read_nonempty_lines(path);
    InitialDataset dataset;
    for (const auto& line : lines) {
        if (line == "INSERT" || line == "END") continue;
        if (!starts_with(line, "KEY:")) continue;
        auto value_pos = line.find(", VALUE:");
        if (value_pos == std::string::npos) throw std::runtime_error("Malformed insert line: " + line);
        auto key = trim(line.substr(4, value_pos - 4));
        auto raw = trim(line.substr(value_pos + 8));
        dataset.push_back({key, deserialize_record(raw)});
    }
    return dataset;
}

static ParsedAssignment parse_assignment_expr(const std::string& lhs, const std::string& rhs) {
    ParsedAssignment pa;
    auto l = trim(lhs);
    auto lb = l.find("[\"");
    auto rb = l.find("\"]");
    if (lb != std::string::npos && rb != std::string::npos) {
        pa.lhs_is_field = true;
        pa.lhs = l.substr(0, lb);
        pa.field = l.substr(lb + 2, rb - (lb + 2));
    } else {
        pa.lhs_is_field = false;
        pa.lhs = l;
    }

    auto tokens = split(rhs, ' ');
    if (tokens.empty()) throw std::runtime_error("Empty RHS in assignment");
    if (tokens.size() == 1) {
        pa.op1 = tokens[0];
    } else if (tokens.size() == 3 && (tokens[1] == "+" || tokens[1] == "-")) {
        pa.op1 = tokens[0];
        pa.op = tokens[1][0];
        pa.op2 = tokens[2];
    } else {
        throw std::runtime_error("Unsupported assignment expression: " + rhs);
    }
    return pa;
}

WorkloadProgram parse_workload_file(const std::string& path) {
    auto lines = read_nonempty_lines(path);
    WorkloadProgram program;
    TransactionTemplate current;
    bool in_txn = false;

    for (const auto& line : lines) {
        if (line == "WORKLOAD" || line == "BEGIN") continue;
        if (line == "END") break;
        if (starts_with(line, "TRANSACTION")) {
            if (in_txn) {
                program.transactions.push_back(current);
                current = {};
            }
            in_txn = true;
            auto pos = line.find("INPUTS:");
            auto end = line.find(')', pos);
            auto inside = trim(line.substr(pos + 7, end - (pos + 7)));
            current.inputs = split(inside, ',');
            continue;
        }
        if (line == "COMMIT") {
            if (in_txn) {
                program.transactions.push_back(current);
                current = {};
                in_txn = false;
            }
            continue;
        }
        if (starts_with(line, "WRITE(")) {
            auto a = line.find('(');
            auto comma = line.find(',', a);
            auto b = line.find(')', comma);
            std::string key_expr = trim(line.substr(a + 1, comma - a - 1));
            std::string record_var = trim(line.substr(comma + 1, b - comma - 1));
            current.operations.push_back(Operation{Operation::Type::WRITE_VAR_RECORD, record_var, key_expr, {}});
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto lhs = trim(line.substr(0, eq));
        auto rhs = trim(line.substr(eq + 1));

        if (starts_with(rhs, "READ(")) {
            auto a = rhs.find('(');
            auto b = rhs.find(')');
            current.operations.push_back(Operation{Operation::Type::READ, lhs, trim(rhs.substr(a + 1, b - a - 1)), {}});
        } else {
            current.operations.push_back(Operation{Operation::Type::ASSIGN, "", "", parse_assignment_expr(lhs, rhs)});
        }
    }
    return program;
}

} // namespace cs223
