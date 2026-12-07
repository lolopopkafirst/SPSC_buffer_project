#include <benchmark/benchmark.h>
#include <thread>
#include "spsc_buffer.hpp"
static void BM_Throughput(benchmark::State& state) {
    const std::size_t capacity = state.range(0);   // размер буфера из ->Arg(...)
    constexpr int N = 1'000'000;                     // сколько элементов передаём за итерацию

    for (auto _ : state) {
        SPSC_buffer q(capacity);

        // consumer: второй поток, забирает N элементов
        std::thread consumer([&q] {
            int received = 0;
            while (received < N) {
                if (auto v = q.pop()) {
                    benchmark::DoNotOptimize(*v);
                    ++received;
                }
            }
        });

        // producer: главный поток, кладёт N элементов
        for (int i = 0; i < N; ) {
            if (q.put(i)) ++i;      // буфер полон → put вернёт false → пробуем снова
        }

        consumer.join();            // ждём, пока consumer заберёт всё
    }
    state.SetItemsProcessed(state.iterations() * N);
}
BENCHMARK(BM_Throughput)
    ->Arg(64)->Arg(1024)->Arg(65536)   // разные размеры буфера
    ->UseRealTime()                     // мерить реальное время, а не CPU главного потока
    ->Unit(benchmark::kMillisecond);