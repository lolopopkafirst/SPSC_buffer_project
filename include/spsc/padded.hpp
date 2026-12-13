#pragma once
#include <cstddef>
#include <atomic>
#include <vector>
#include <iostream>
#include <new>

template <typename T>
class PaddedQueue{
    private:
        std::vector<T> data;
        alignas(128) std::atomic<std::size_t> push_point{0}; // push thread (producer) toadd alignas of cache line // only true sharing
        alignas(128) std::atomic<std::size_t> pop_point{0}; //  pop thread (consumer), allignas -> false sharing


    public:
        explicit PaddedQueue(std::size_t capacity) : data(capacity + 1) {}

        [[nodiscard("see if put was successful")]] bool try_push(const T& val) ;
        [[nodiscard("use the value of pop")]] bool try_pop(T&) ;


};
template <typename T>
bool PaddedQueue<T>::try_push(const T& val) {
    auto curr = push_point.load();
    auto curr_next = (curr + 1) % data.size();
        // if(curr_next == pop_point.load()){ 
        //     return false; 
        // }
    data[curr] = val;
    push_point.store(curr_next);
    return true;
} 

template <typename T>
bool PaddedQueue<T>::try_pop(T& val) {
    auto to_delete = pop_point.load();
    if(to_delete == push_point.load()){
        return false;
    }
    val = data[to_delete];
    pop_point.store((to_delete + 1) % data.size());
    return true;
}

