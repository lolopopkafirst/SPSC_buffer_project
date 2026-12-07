#include "spsc_buffer.hpp"
#include <iostream>

bool SPSC_buffer::put (int val) noexcept{ 
    auto curr = SPSC_buffer::head.load();
    auto curr_next = (curr + 1) % SPSC_buffer::data.size();
    if(curr_next == tail.load()){ 
        return false; 
    }
    SPSC_buffer::data[head.load()] = val;
    SPSC_buffer::head.store(curr_next);
    return true;
} 
std::optional<int> SPSC_buffer::pop() noexcept{
    auto to_delete = SPSC_buffer::tail.load();
    if(to_delete == SPSC_buffer::head.load()){
        return std::nullopt;
    }
    auto to_delete_new = (to_delete + 1) % SPSC_buffer::data.size();
    std::optional<int> res = std::make_optional<int>(SPSC_buffer::data[to_delete]);
    SPSC_buffer::tail.store(to_delete_new);
    return res;
}
void SPSC_buffer::print(){
    std::cout << "head at: " << SPSC_buffer::head.load() << "\n";
    std::cout << "tail at: " << SPSC_buffer::tail.load() << "\n";
    std::cout << '[';
            for(auto start = data.begin() ; start != data.end() ; start++){
                std::cout << *start<< ", ";
            }
            std::cout << "]\n";
}

//[0 ]
//[t h]