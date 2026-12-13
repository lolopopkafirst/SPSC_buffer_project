#include <benchmark/benchmark.h>

#include <thread>

#include "spsc/baseline.hpp"
#include "spsc/padded.hpp"
#include "spsc/cached.hpp"
#include "spsc/padded_order.hpp"
#include "spsc/padded_64.hpp"

// Two-thread throughput: the main thread produces N ints, a second thread consumes them.
// One benchmark iteration = N items through the queue. The queue is a template parameter so
// all variants run in the same process under the same conditions.
template <typename Queue>
static void BM_Throughput(benchmark::State& state) {
    const auto capacity = static_cast<std::size_t>(state.range(0));
    constexpr int N = 1'000'000;

    for (auto _ : state) {
        Queue q(capacity);

        // consumer: second thread, pops N items
        std::thread consumer([&q] {
            int received = 0;
            int out = 0;
            while (received < N) {
                if (q.try_pop(out)) {
                    benchmark::DoNotOptimize(out);
                    ++received;
                }
            }
        });

        // producer: main thread, pushes N items; full -> retry
        for (int i = 0; i < N;) {
            if (q.try_push(i)) ++i;
        }

        consumer.join();
    }
    state.SetItemsProcessed(state.iterations() * N);
}

#define SPSC_THROUGHPUT(Queue)                    \
    BENCHMARK_TEMPLATE(BM_Throughput, Queue)      \
        ->Arg(64)->Arg(256)->Arg(1024)->Arg(4096) \
        ->UseRealTime()                           \
        ->Unit(benchmark::kMillisecond)

SPSC_THROUGHPUT(BaselineQueue<int>);
SPSC_THROUGHPUT(PaddedQueue<int>);
SPSC_THROUGHPUT(Padded_64_Queue<int>);
SPSC_THROUGHPUT(Padded_Order_Queue<int>);
SPSC_THROUGHPUT(CachedQueue<int>);
