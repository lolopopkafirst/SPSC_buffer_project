#include <benchmark/benchmark.h>


#include "spsc/baseline.hpp"
#include "spsc/padded.hpp"
#include "spsc/cached.hpp"

// Single-thread push+pop: cost of the instructions alone, no cross-core traffic.
template <typename Queue>
static void BM_PutPop_SingleThread(benchmark::State& state) {
    Queue q(1024);
    int out = 0;
    for (auto _ : state) {
        (void)q.try_push(42);
        benchmark::DoNotOptimize(q.try_pop(out));
    }
    state.SetItemsProcessed(state.iterations());
}

BENCHMARK_TEMPLATE(BM_PutPop_SingleThread, BaselineQueue<int>);
BENCHMARK_TEMPLATE(BM_PutPop_SingleThread, PaddedQueue<int>);
BENCHMARK_TEMPLATE(BM_PutPop_SingleThread, CachedQueue<int>);
