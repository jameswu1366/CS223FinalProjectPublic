#pragma once

#include "common.h"

namespace cs223 {

struct ParsedAssignment {
    std::string lhs;
    std::string field;
    bool lhs_is_field{false};
    std::string op1;
    char op{0};
    std::string op2;
};

struct Operation {
    enum class Type { READ, ASSIGN, WRITE_VAR_RECORD };
    Type type;
    std::string target_var;   // READ target var OR WRITE source record var
    std::string key_expr;     // placeholder for READ/WRITE
    ParsedAssignment assignment;
};

struct TransactionTemplate {
    std::vector<std::string> inputs;
    std::vector<Operation> operations;
};

struct WorkloadProgram {
    std::vector<TransactionTemplate> transactions;
};

using InitialDataset = std::vector<std::pair<std::string, Record>>;

InitialDataset parse_initial_data_file(const std::string& path);
WorkloadProgram parse_workload_file(const std::string& path);

} // namespace cs223
