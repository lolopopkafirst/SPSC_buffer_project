cmake_minimum_required(VERSION 3.20)
project(SPSC_buffer_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(spsc_buffer INTERFACE)

target_include_directories(spsc_buffer INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
include(FetchContent)
FetchContent_Declare(
    benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.1
)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(benchmark)

add_executable(spsc_bench bench/spsc_bench.cpp bench/BM_Throughput.cpp)
target_link_libraries(spsc_bench PRIVATE spsc_buffer benchmark::benchmark_main)
target_compile_options(spsc_bench PRIVATE -Wall -Wextra -Wpedantic)
add_executable(spsc_simple tests/simple.cpp)
target_link_libraries(spsc_simple PRIVATE spsc_buffer)

# Fixed-work executables for Instruments CPU Counters (no arguments needed).
# Each entry is <target suffix>:<queue class>.
foreach(entry baseline:BaselineQueue padded:PaddedQueue padded_64:Padded_64_Queue
              padded_order:Padded_Order_Queue cached:CachedQueue)
    string(REPLACE ":" ";" parts ${entry})
    list(GET parts 0 name)
    list(GET parts 1 queue)
    add_executable(spsc_counters_${name} bench/cache_probe.cpp)
    target_link_libraries(spsc_counters_${name} PRIVATE spsc_buffer)
    target_compile_definitions(spsc_counters_${name} PRIVATE SPSC_QUEUE=${queue})
    target_compile_options(spsc_counters_${name} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()
