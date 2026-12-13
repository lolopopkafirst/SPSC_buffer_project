#pragma once
#include <cstddef>
#include <atomic>
#include <vector>

template <typename T>
class CachedQueue{
    private:
        std::vector<T> data;
        alignas(128) std::size_t cached_push_point{0}; // consumer-only copy of push_point
        alignas(128) std::atomic<std::size_t> push_point{0}; // written by producer, read by consumer
        
        alignas(128) std::size_t cached_pop_point{0};  // producer-only copy of pop_point
        alignas(128) std::atomic<std::size_t> pop_point{0};  // written by consumer, read by producer

    public:
        explicit CachedQueue(std::size_t capacity) : data(capacity + 1) {}

        [[nodiscard("see if put was successful")]] bool try_push(const T& val) ;
        [[nodiscard("use the value of pop")]] bool try_pop(T&) ;


};
template <typename T>
bool CachedQueue<T>::try_push(const T& val) {
    auto curr = push_point.load(std::memory_order_relaxed);
    auto curr_next = (curr + 1) % data.size(); 
    if(curr_next == cached_pop_point){ 
        cached_pop_point = pop_point.load(std::memory_order_acquire);
        if(curr_next == cached_pop_point){
            return false;
        }
    }
    data[curr] = val;
    push_point.store(curr_next, std::memory_order_release);
    return true;
} 

template <typename T>
bool CachedQueue<T>::try_pop(T& val) {
    auto to_delete = pop_point.load(std::memory_order_relaxed);
    if(to_delete == cached_push_point){
        cached_push_point = push_point.load(std::memory_order_acquire);
        if(to_delete == cached_push_point){
            return false;
        }
        
    }
    val = data[to_delete];
    std::size_t new_pop = (to_delete + 1) % data.size();
    pop_point.store(new_pop, std::memory_order_release);
    return true;
}
