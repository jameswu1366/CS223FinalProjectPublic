cmake_minimum_required(VERSION 3.16)
project(cs223_txn_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

set(VCPKG_INSTALLED "C:/vcpkg/installed/x64-windows")

set(ROCKSDB_INCLUDE_DIR "${VCPKG_INSTALLED}/include")
set(ROCKSDB_LIBRARY_RELEASE "${VCPKG_INSTALLED}/lib/rocksdb.lib")
set(ROCKSDB_LIBRARY_DEBUG   "${VCPKG_INSTALLED}/debug/lib/rocksdbd.lib")

set(ZLIB_INCLUDE_DIR "${VCPKG_INSTALLED}/include")
set(ZLIB_LIBRARY_RELEASE "${VCPKG_INSTALLED}/lib/zlib.lib")
set(ZLIB_LIBRARY_DEBUG   "${VCPKG_INSTALLED}/debug/lib/zlibd.lib")

if(NOT EXISTS "${ROCKSDB_INCLUDE_DIR}/rocksdb/db.h")
  message(FATAL_ERROR "RocksDB headers not found.")
endif()

if(NOT EXISTS "${ROCKSDB_LIBRARY_RELEASE}")
  message(FATAL_ERROR "RocksDB release library not found.")
endif()

if(NOT EXISTS "${ROCKSDB_LIBRARY_DEBUG}")
  message(FATAL_ERROR "RocksDB debug library not found.")
endif()

if(NOT EXISTS "${ZLIB_LIBRARY_RELEASE}")
  message(FATAL_ERROR "zlib release library not found.")
endif()

if(NOT EXISTS "${ZLIB_LIBRARY_DEBUG}")
  message(FATAL_ERROR "zlib debug library not found.")
endif()

add_executable(cs223_txn_engine
  src/main.cpp
  src/common.cpp
  src/storage.cpp
  src/parser.cpp
  src/workload.cpp
  src/lock_manager.cpp
  src/transaction.cpp
)

target_include_directories(cs223_txn_engine PRIVATE
  src
  "${ROCKSDB_INCLUDE_DIR}"
  "${ZLIB_INCLUDE_DIR}"
)

target_link_libraries(cs223_txn_engine PRIVATE
  Threads::Threads
  optimized "${ROCKSDB_LIBRARY_RELEASE}"
  debug     "${ROCKSDB_LIBRARY_DEBUG}"
  optimized "${ZLIB_LIBRARY_RELEASE}"
  debug     "${ZLIB_LIBRARY_DEBUG}"
  Rpcrt4
  Shlwapi
)