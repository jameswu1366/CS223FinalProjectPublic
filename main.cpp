#include "parser.h"
#include "transaction.h"
#include "workload.h"
#include <filesystem>
#include <iomanip>

using namespace cs223;

struct CliArgs {
    std::string db_path;
    std::string input_path;
    std::string workload_path;
    Protocol protocol{Protocol::OCC};
    size_t threads{4};
    size_t txns_per_thread{1000};
    double hot_probability{0.2};
    size_t hotset_size{10};
};

static void usage() {
    std::cerr << "Usage: ./cs223_txn_engine --db <db_path> --input <input.txt> --workload <workload.txt> "
              << "--protocol <occ|c2pl> --threads <n> --txn-per-thread <n> --hot-prob <0..1> --hotset <n>\n";
}

static CliArgs parse_args(int argc, char** argv) {
    CliArgs args;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) throw std::runtime_error("Missing value for argument: " + std::string(argv[i]));
        std::string k = argv[i], v = argv[i + 1];
        if (k == "--db") args.db_path = v;
        else if (k == "--input") args.input_path = v;
        else if (k == "--workload") args.workload_path = v;
        else if (k == "--protocol") args.protocol = (to_upper(v) == "OCC" ? Protocol::OCC : Protocol::C2PL);
        else if (k == "--threads") args.threads = std::stoull(v);
        else if (k == "--txn-per-thread") args.txns_per_thread = std::stoull(v);
        else if (k == "--hot-prob") args.hot_probability = std::stod(v);
        else if (k == "--hotset") args.hotset_size = std::stoull(v);
        else throw std::runtime_error("Unknown argument: " + k);
    }
    if (args.db_path.empty() || args.input_path.empty() || args.workload_path.empty()) {
        throw std::runtime_error("--db, --input, and --workload are required");
    }
    return args;
}

int main(int argc, char** argv) {
    try {
        if (argc < 7) {
            usage();
            return 1;
        }
        auto args = parse_args(argc, argv);
        if (std::filesystem::exists(args.db_path)) std::filesystem::remove_all(args.db_path);

        StorageEngine storage(args.db_path);
        auto initial = parse_initial_data_file(args.input_path);
        for (const auto& [key, record] : initial) storage.insert(key, record);

        auto program = parse_workload_file(args.workload_path);
        if (program.transactions.empty()) throw std::runtime_error("No transactions found in workload");

        WorkloadSampler sampler(program, storage, args.hot_probability, args.hotset_size);
        TransactionManager manager(storage);

        auto start = Clock::now();
        auto stats = manager.run(sampler, RunConfig{args.protocol, args.threads, args.txns_per_thread});
        auto total_us = std::chrono::duration_cast<Micros>(Clock::now() - start).count();

        double seconds = static_cast<double>(total_us) / 1'000'000.0;
        uint64_t committed = stats->committed.load();
        uint64_t retries = stats->retries.load();
        uint64_t failed_validations = stats->failed_validations.load();
        uint64_t lock_failures = stats->lock_failures.load();
        double throughput = seconds > 0 ? committed / seconds : 0.0;
        double avg_response_us = committed > 0 ? static_cast<double>(stats->total_response_us.load()) / committed : 0.0;

        std::cout << std::fixed << std::setprecision(2);
        std::cout << "protocol=" << (args.protocol == Protocol::OCC ? "OCC" : "C2PL") << "\n";
        std::cout << "threads=" << args.threads << "\n";
        std::cout << "transactions_committed=" << committed << "\n";
        std::cout << "retries=" << retries << "\n";
        std::cout << "failed_validations=" << failed_validations << "\n";
        std::cout << "lock_failures=" << lock_failures << "\n";
        std::cout << "elapsed_seconds=" << seconds << "\n";
        std::cout << "throughput_txn_per_sec=" << throughput << "\n";
        std::cout << "avg_response_time_us=" << avg_response_us << "\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
