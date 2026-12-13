#include <cstdio>
#include "spsc/baseline.hpp"

int main() {
    BaselineQueue<int> q(3);
    int x;


    std::printf("pop from empty: %d (expect 0)\n", q.try_pop(x));


    std::printf("push 1: %d (expect 1)\n", q.try_push(1));
    std::printf("push 2: %d (expect 1)\n", q.try_push(2));
    std::printf("push 3: %d (expect 1)\n", q.try_push(3));
    std::printf("push 4: %d (expect 0, full)\n", q.try_push(4));

  
    while (q.try_pop(x)) std::printf("pop: %d\n", x);


    for (int i = 10; i < 20; ++i) {
        (void)q.try_push(i);
        (void)q.try_pop(x);
        std::printf("%d ", x);
    }
    std::printf("(expect 10..19)\n");
}