// tests/dsa_test.cpp - tests for core/dsa/{VectorList,LinkedList,Queue}.hpp
// Build: g++ -std=c++17 -Wall -Wextra -Werror tests/dsa_test.cpp -o dsa_test && ./dsa_test
#define DSA_VERIFY_SPLIT  // makes split_after walk the list and check keep_count
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <utility>

#include "../core/dsa/Live.hpp"
#include "../core/dsa/VectorList.hpp"

static int g_checks = 0;
static int g_fails = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) { ++g_fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

#define CHECK_THROWS(expr, ExType)                                               \
    do {                                                                         \
        ++g_checks;                                                              \
        bool threw = false;                                                      \
        try { (void)(expr); } catch (const ExType&) { threw = true; }            \
        if (!threw) { ++g_fails; std::printf("FAIL %s:%d  %s did not throw %s\n", __FILE__, __LINE__, #expr, #ExType); } \
    } while (0)

// ---------------------------------------------------------------- VectorList

static void test_vectorlist() {
    VectorList<int> v;
    CHECK(v.empty());
    CHECK(v.capacity() == 0);
    CHECK_THROWS(v.pop_back(), std::out_of_range);

    for (int i = 0; i < 9; ++i) v.push_back(i);
    CHECK(v.size() == 9);
    CHECK(v.capacity() == 16);      // 0 -> 8 -> 16
    CHECK(v.resize_count() == 2);
    CHECK(v[0] == 0 && v[8] == 8);
    CHECK(v.at(8) == 8);
    CHECK_THROWS(v.at(9), std::out_of_range);

    v.pop_back();                   // [0..7]
    CHECK(v.size() == 8);

    v.swap_remove(0);               // [7,1,2,3,4,5,6]
    CHECK(v.size() == 7 && v[0] == 7 && v[1] == 1 && v[6] == 6);
    v.swap_remove(6);               // remove last: [7,1,2,3,4,5]
    CHECK(v.size() == 6 && v[0] == 7 && v[5] == 5);
    CHECK_THROWS(v.swap_remove(6), std::out_of_range);
    CHECK_THROWS(v.swap_remove(99), std::out_of_range);

    VectorList<int> copy(v);        // deep copy
    copy[0] = 999;
    CHECK(v[0] == 7);
    CHECK(copy.size() == v.size());

    VectorList<int> moved(std::move(copy));
    CHECK(moved.size() == 6 && moved[0] == 999);
    CHECK(copy.size() == 0 && copy.capacity() == 0);  // moved-from is empty

    VectorList<int> a;
    a = v;                          // copy assign
    CHECK(a.size() == 6 && a[0] == 7);
    a = std::move(moved);           // move assign
    CHECK(a.size() == 6 && a[0] == 999);

    std::size_t cap = a.capacity();
    a.clear();
    CHECK(a.empty() && a.capacity() == cap);
}

int main() {
    test_vectorlist();
    CHECK(dsa::live_allocations() == 0);   // every structure is gone: zero leaks

    std::printf("%d checks, %d failed, live_allocations = %zu\n", g_checks, g_fails, dsa::live_allocations());
    return g_fails == 0 ? 0 : 1;
}