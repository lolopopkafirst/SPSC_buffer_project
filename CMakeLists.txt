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