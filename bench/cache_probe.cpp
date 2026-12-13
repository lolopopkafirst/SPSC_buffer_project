// Fixed-work two-thread run for hardware counters (Instruments, CPU Counters).
// Needs no arguments or environment: CMake builds one executable per queue variant and
// selects the queue with -DSPSC_QUEUE=<ClassName>. Every variant moves the same number of
// items through a queue of the same capacity, so raw counter totals are directly comparable.
#include <cstdint>
#include <cstdio>
#include <thread>

#include "spsc/baseline.hpp"
#include "spsc/cached.hpp"
#include "spsc/padded.hpp"
#include "spsc/padded_64.hpp"
#include "spsc/padded_order.hpp"

#define SPSC_STR2(x) #x
#define SPSC_STR(x) SPSC_STR2(x)

int main() {
    constexpr std::size_t kCapacity = 1024;
    constexpr std::int64_t kItems = 200'000'000;

    SPSC_QUEUE<int> q(kCapacity);
    std::int64_t checksum = 0;

    std::thread consumer([&] {
        int out = 0;
        std::int64_t received = 0;
        std::int64_t sum = 0;
        while (received < kItems) {
            if (q.try_pop(out)) {
                sum += out;
                ++received;
            }
        }
        checksum = sum;
    });

    for (std::int64_t i = 0; i < kItems;) {
        if (q.try_push(static_cast<int>(i))) ++i;
    }
    consumer.join();

    // Expected checksum = 0 + 1 + ... + (kItems - 1); a mismatch means lost/duplicated items.
    const std::int64_t expected = kItems * (kItems - 1) / 2;
    std::printf("%s: %lld items, capacity %zu, checksum %s\n", SPSC_STR(SPSC_QUEUE),
                static_cast<long long>(kItems), kCapacity, checksum == expected ? "ok" : "WRONG");
    return checksum == expected ? 0 : 1;
}
