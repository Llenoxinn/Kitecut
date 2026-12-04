// core/dsa/Live.hpp - counts the heap blocks our data structures own right now.
// Every `new` in core/dsa adds 1, every `delete` subtracts 1. When all lists are
// gone it must be 0, which proves there are no leaks (MinGW here has no
// AddressSanitizer). The F3 overlay shows it live.
#pragma once

namespace dsa {

inline int &live_allocations() {
    static int count = 0;
    return count;
}

}  // namespace dsa
