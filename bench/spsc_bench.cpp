#include <benchmark/benchmark.h>
#include "spsc_buffer.hpp"

static void BM_PutPop_SingleThread(benchmark::State& state) {
    SPSC_buffer q(1024);
    for (auto _ : state) {
        (void)q.put(42);
        benchmark::DoNotOptimize(q.pop());
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_PutPop_SingleThread);