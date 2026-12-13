// Two-thread stress test for every queue variant.
//
// The producer pushes the sequence 0, 1, 2, ... N-1. The consumer checks that every popped value
// is exactly the next expected one, so any loss, duplication or reordering is detected at the
// first wrong value. Small capacities (1, 2, 3) force constant full/empty transitions and
// wraparound; a non-power-of-two capacity checks the modulo path.
//
// A broken queue must not hang the test (lost items would make a naive consumer spin forever):
// after the producer is done, the consumer drains what is left and then stops.
//
// Build both ways: spsc_stress (normal) and spsc_stress_tsan (-fsanitize=thread).
// Exit code 0 = all cases passed.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <thread>

#include "spsc/baseline.hpp"
#include "spsc/cached.hpp"
#include "spsc/padded.hpp"
#include "spsc/padded_64.hpp"
#include "spsc/padded_order.hpp"

#ifndef STRESS_ITEMS
#define STRESS_ITEMS 2'000'000
#endif

using Value = std::uint64_t;

struct Result {
    std::uint64_t received = 0;
    std::uint64_t first_bad_index = 0;  // valid if bad
    Value first_bad_value = 0;
    bool bad = false;
};

template <typename Queue>
bool run_case(const char* name, std::size_t capacity) {
    constexpr std::uint64_t kItems = STRESS_ITEMS;
    Queue q(capacity);
    std::atomic<bool> producer_done{false};
    Result r;

    std::thread consumer([&] {
        Value v = 0;
        while (r.received < kItems) {
            if (q.try_pop(v)) {
                if (!r.bad && v != r.received) {
                    r.bad = true;
                    r.first_bad_index = r.received;
                    r.first_bad_value = v;
                }
                ++r.received;
            } else if (producer_done.load(std::memory_order_acquire)) {
                // Producer finished: drain whatever is still in the queue, then stop.
                while (q.try_pop(v)) {
                    if (!r.bad && v != r.received) {
                        r.bad = true;
                        r.first_bad_index = r.received;
                        r.first_bad_value = v;
                    }
                    ++r.received;
                }
                break;
            }
        }
    });

    for (Value i = 0; i < kItems;) {
        if (q.try_push(i)) ++i;
    }
    producer_done.store(true, std::memory_order_release);
    consumer.join();

    const bool ok = !r.bad && r.received == kItems;
    std::printf("%-20s cap %5zu: %s", name, capacity, ok ? "ok" : "FAIL");
    if (r.bad) {
        std::printf("  (item #%llu: expected %llu, got %llu)",
                    static_cast<unsigned long long>(r.first_bad_index),
                    static_cast<unsigned long long>(r.first_bad_index),
                    static_cast<unsigned long long>(r.first_bad_value));
    }
    if (r.received != kItems) {
        std::printf("  (received %llu of %llu)", static_cast<unsigned long long>(r.received),
                    static_cast<unsigned long long>(kItems));
    }
    std::printf("\n");
    return ok;
}

template <typename Queue>
int run_all(const char* name) {
    int failures = 0;
    for (std::size_t capacity : {1, 2, 3, 64, 1000, 4096}) {
        if (!run_case<Queue>(name, capacity)) ++failures;
    }
    return failures;
}

int main() {
    std::printf("stress: %llu items per case\n", static_cast<unsigned long long>(STRESS_ITEMS));
    int failures = 0;
    failures += run_all<BaselineQueue<Value>>("BaselineQueue");
    failures += run_all<PaddedQueue<Value>>("PaddedQueue");
    failures += run_all<Padded_64_Queue<Value>>("Padded_64_Queue");
    failures += run_all<Padded_Order_Queue<Value>>("Padded_Order_Queue");
    failures += run_all<CachedQueue<Value>>("CachedQueue");
    if (failures == 0) {
        std::printf("ALL PASSED\n");
    } else {
        std::printf("%d case(s) FAILED\n", failures);
    }
    return failures == 0 ? 0 : 1;
}
