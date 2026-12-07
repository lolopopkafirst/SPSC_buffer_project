#include <cstddef>
#include <atomic>
#include <vector>
#include <optional>


class SPSC_buffer{
    private:
        std::vector<int> data;
        std::atomic<std::size_t> head{0};
        std::atomic<std::size_t> tail{0};

    public:
        explicit SPSC_buffer(std::size_t capacity) : data(capacity + 1) {};

        [[nodiscard("see if put was sucessuful")]] bool put(int i) noexcept;
        [[nodiscard("use the value of pop")]] std::optional<int> pop() noexcept;\
        void print();

};



// try on bechmarks cpph instead hpp , using not using noexpect, explicit and constructor with {} istead of build in 