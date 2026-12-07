#include <cstddef>
#include <atomic>
#include <vector>
#include <optional>
#include <iostream>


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

inline bool SPSC_buffer::put (int val) noexcept{ 
    auto curr = SPSC_buffer::head.load();
    auto curr_next = (curr + 1) % SPSC_buffer::data.size();
    if(curr_next == tail.load()){ 
        return false; 
    }
    SPSC_buffer::data[head.load()] = val;
    SPSC_buffer::head.store(curr_next);
    return true;
} 

inline std::optional<int> SPSC_buffer::pop() noexcept{
    auto to_delete = SPSC_buffer::tail.load();
    if(to_delete == SPSC_buffer::head.load()){
        return std::nullopt;
    }
    std::optional<int> res = std::make_optional<int>(SPSC_buffer::data[to_delete]);
    SPSC_buffer::tail.store((to_delete + 1) % SPSC_buffer::data.size());
    return res;
}

inline void SPSC_buffer::print(){
    std::cout << "head at: " << SPSC_buffer::head.load() << "\n";
    std::cout << "tail at: " << SPSC_buffer::tail.load() << "\n";
    std::cout << '[';
            for(auto start = data.begin() ; start != data.end() ; start++){
                std::cout << *start<< ", ";
            }
            std::cout << "]\n";
}



// try on bechmarks cpph instead hpp , using not using noexpect, explicit and constructor with {} istead of build in 