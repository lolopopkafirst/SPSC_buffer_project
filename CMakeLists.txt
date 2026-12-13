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

# Two-thread stress test (sequence numbers: loss, duplication, reordering) for all variants.
add_executable(spsc_stress tests/stress.cpp)
target_link_libraries(spsc_stress PRIVATE spsc_buffer)
target_compile_options(spsc_stress PRIVATE -Wall -Wextra -Wpedantic)

# Same test under ThreadSanitizer: reports data races (e.g. missing acquire/release).
# Fewer items: TSan slows execution down by roughly 5-15x.
add_executable(spsc_stress_tsan tests/stress.cpp)
target_link_libraries(spsc_stress_tsan PRIVATE spsc_buffer)
target_compile_definitions(spsc_stress_tsan PRIVATE STRESS_ITEMS=200000)
target_compile_options(spsc_stress_tsan PRIVATE -Wall -Wextra -Wpedantic -fsanitize=thread -g -O1)
target_link_options(spsc_stress_tsan PRIVATE -fsanitize=thread)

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
