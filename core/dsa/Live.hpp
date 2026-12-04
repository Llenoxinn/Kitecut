// core/dsa/Live.hpp - counts live heap blocks owned by the data structures.
// Every `new` a structure makes bumps the counter; every `delete` lowers it.
// When all structures are destroyed it must read 0 (the leak check on this MinGW,
// which has no AddressSanitizer). The F3 overlay shows it live.
#pragma once
#include <cstddef>

namespace dsa {

inline std::size_t& live_allocations() {
    static std::size_t count = 0;
    return count;
}

// Allocate an array of n default-constructed T and count it as one block.
template <typename T>
T* new_array(std::size_t n) {
    T* p = new T[n];
    ++live_allocations();
    return p;
}

// Free an array from new_array. Null is fine and is not counted.
template <typename T>
void delete_array(T* p) {
    if (p) {
        delete[] p;
        --live_allocations();
    }
}

}  // namespace dsa
