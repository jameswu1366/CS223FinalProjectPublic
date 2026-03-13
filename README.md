# CS223 Project 1 - C++ Transaction Processing Layer

This project implements a multi-threaded transaction layer in C++ on top of RocksDB, with support for:

- **Optimistic Concurrency Control (OCC)**
- **Conservative Two-Phase Locking (C2PL)**
- random workload sampling with configurable **threads**, **hotset size**, and **contention probability**
- structured values stored as records/maps
- command-line execution for multiple workloads

## Project layout

```text
cs223_project_cpp/
├── CMakeLists.txt
├── README.md
├── experiment.ps1
├── examples/
│   ├── input1.txt
│   ├── input2.txt
│   ├── workload1.txt
│   └── workload2.txt
└── src/
    ├── common.*
    ├── storage.*
    ├── parser.*
    ├── workload.*
    ├── lock_manager.*
    ├── transaction.*
    └── main.cpp
```

## Requirements

- C++20 compiler
- CMake >= 3.16
- RocksDB development package
- pthreads

## Build

```bash
mkdir -p build
cd build
cmake ..
make -j
```

This creates:

```bash
./cs223_txn_engine
```

## Run

### Workload 1 with OCC

```bash
./cs223_txn_engine \
  --db ./db_occ_w1 \
  --input ../examples/input1.txt \
  --workload ../examples/workload1.txt \
  --protocol occ \
  --threads 4 \
  --txn-per-thread 2000 \
  --hot-prob 0.20 \
  --hotset 20
```

### Workload 1 with Conservative 2PL

```bash
./cs223_txn_engine \
  --db ./db_c2pl_w1 \
  --input ../examples/input1.txt \
  --workload ../examples/workload1.txt \
  --protocol c2pl \
  --threads 4 \
  --txn-per-thread 2000 \
  --hot-prob 0.20 \
  --hotset 20
```

## How it works

### Storage layer

- Uses RocksDB as the persistent key-value engine.
- Stores records as serialized structured maps.
- Maintains an in-process version counter per key for OCC validation.

### OCC

- Reads execute without locks.
- Each transaction tracks a read set and write buffer.
- Commit is validated **sequentially**.
- If any version changed since the read phase, the transaction retries after exponential backoff.

### Conservative 2PL

- The workload sampler determines all keys before execution.
- The transaction tries to acquire **all exclusive locks** up front.
- If any lock is unavailable, it acquires none and retries with backoff.
- Locks are released at commit.

## Metrics printed

The engine prints:

- protocol
- threads
- committed transactions
- retries
- failed OCC validations
- failed lock acquisitions
- elapsed time
- throughput (txn/sec)
- average response time (microseconds)

## Notes / assumptions

- This implementation assumes transactions eventually commit and does not implement crash recovery.
- Placeholder keys such as `D_KEY`, `S_KEY_1`, `W_KEY`, etc. are bound to keys by prefix when possible; otherwise they are drawn from the full keyspace.

### Prompts For Experiment

See file "experiment.ps1"
