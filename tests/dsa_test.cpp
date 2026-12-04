// tests/dsa_test.cpp - tests for core/dsa/{VectorList,LinkedList,Queue}.hpp
// Build: g++ -std=c++17 -Wall -Wextra -Werror tests/dsa_test.cpp -o dsa_test && ./dsa_test
// Built without NDEBUG, so the debug asserts (index range, split_after keep_count) are on.
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>

#include "../core/dsa/Live.hpp"
#include "../core/dsa/VectorList.hpp"
#include "../core/dsa/LinkedList.hpp"
#include "../core/dsa/Queue.hpp"

static int g_checks = 0;
static int g_fails = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) { ++g_fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

// ---------------------------------------------------------------- VectorList

static void test_vectorlist() {
    const std::size_t base = dsa::live_allocations();
    {
        VectorList<int> v;
        CHECK(v.empty() && v.capacity() == 0);
        CHECK(!v.pop_back());                 // empty: nothing to pop

        for (int i = 0; i < 9; ++i) v.push_back(i);
        CHECK(v.size() == 9);
        CHECK(v.capacity() == 16);            // 0 -> 8 -> 16
        CHECK(v.resize_count() == 2);
        CHECK(v[0] == 0 && v[8] == 8);

        CHECK(v.pop_back());                  // [0..7]
        CHECK(v.size() == 8);

        CHECK(v.swap_remove(0));              // [7,1,2,3,4,5,6]
        CHECK(v.size() == 7 && v[0] == 7 && v[1] == 1 && v[6] == 6);
        CHECK(v.swap_remove(6));              // remove last: [7,1,2,3,4,5]
        CHECK(v.size() == 6 && v[0] == 7 && v[5] == 5);
        CHECK(!v.swap_remove(6));             // out of range: nothing happens
        CHECK(!v.swap_remove(99));
        CHECK(v.size() == 6);

        VectorList<int> copy(v);              // deep copy
        copy[0] = 999;
        CHECK(v[0] == 7 && copy.size() == v.size());

        VectorList<int> moved(std::move(copy));
        CHECK(moved.size() == 6 && moved[0] == 999);
        CHECK(copy.size() == 0 && copy.capacity() == 0);  // moved-from is empty

        VectorList<int> a;
        a = v;                                // copy assign
        CHECK(a.size() == 6 && a[0] == 7);
        a = std::move(moved);                 // move assign
        CHECK(a.size() == 6 && a[0] == 999);

        std::size_t cap = a.capacity();
        a.clear();
        CHECK(a.empty() && a.capacity() == cap);

        VectorList<int>& alias = v;           // self-assignment leaves the list intact
        v = alias;
        CHECK(v.size() == 6 && v[0] == 7 && v[5] == 5);
    }
    CHECK(dsa::live_allocations() == base);

    // push_back of an element of the same full list (the buffer moves under it)
    {
        VectorList<std::string> s;
        for (int i = 0; i < 8; ++i) s.push_back(std::string(40, static_cast<char>('a' + i)));
        CHECK(s.size() == 8 && s.capacity() == 8);
        s.push_back(s[0]);
        CHECK(s.size() == 9 && s[8] == std::string(40, 'a') && s[0] == std::string(40, 'a'));
    }
    {
        VectorList<std::string> s;
        for (int i = 0; i < 8; ++i) s.push_back(std::string(40, static_cast<char>('a' + i)));
        s.push_back(std::move(s[0]));
        CHECK(s.size() == 9 && s[8] == std::string(40, 'a'));
        CHECK(s[1] == std::string(40, 'b') && s[7] == std::string(40, 'h'));
    }
    CHECK(dsa::live_allocations() == base);
}

// ---------------------------------------------------------------- LinkedList

struct Ribbon { int index; int points; };
using Tail = LinkedList<Ribbon>;

static Tail make_tail(int n) {
    Tail t;
    for (int i = 0; i < n; ++i) t.push_back(Ribbon{i, i * 10});
    return t;
}

static Tail::Node* node_at(const Tail& l, int i) {
    Tail::Node* c = l.head();
    while (i-- > 0) c = c->next;
    return c;
}

// Every prev/next link agrees, ends are null, and size matches a real walk.
static bool chain_ok(const Tail& l) {
    std::size_t n = 0;
    Tail::Node* prev = nullptr;
    for (Tail::Node* c = l.head(); c; c = c->next) {
        if (c->prev != prev) return false;
        prev = c;
        ++n;
    }
    if (prev != l.tail()) return false;
    if (l.head() && l.head()->prev) return false;
    return n == l.size();
}

static void test_linkedlist() {
    const std::size_t base = dsa::live_allocations();

    // append
    {
        Tail t = make_tail(5);
        CHECK(t.size() == 5 && chain_ok(t) && !t.empty());
        CHECK(t.head()->value.index == 0 && t.tail()->value.index == 4);
    }
    CHECK(dsa::live_allocations() == base);

    // split in the middle; keep_count comes from the stored ribbon index
    {
        Tail t = make_tail(6);
        Tail::Node* cut = node_at(t, 2);
        Tail dropped = t.split_after(cut, static_cast<std::size_t>(cut->value.index) + 1);
        CHECK(t.size() == 3 && dropped.size() == 3);
        CHECK(chain_ok(t) && chain_ok(dropped));
        CHECK(t.tail() == cut && cut->next == nullptr);
        CHECK(dropped.head()->value.index == 3 && dropped.tail()->value.index == 5);
        CHECK(dropped.head()->prev == nullptr);

        t.push_back(Ribbon{99, 0});         // kept tail is still appendable
        CHECK(t.size() == 4 && chain_ok(t));
        CHECK(t.tail()->value.index == 99 && t.tail()->prev == cut);
    }
    CHECK(dsa::live_allocations() == base);

    // the dropped chain is its own owner and frees when it dies
    {
        Tail t = make_tail(6);
        CHECK(dsa::live_allocations() == base + 6);
        {
            Tail dropped = t.split_after(node_at(t, 2), 3);
            CHECK(dsa::live_allocations() == base + 6);   // nothing allocated or freed by the cut
        }
        CHECK(dsa::live_allocations() == base + 3);
    }
    CHECK(dsa::live_allocations() == base);

    // cut after the first link
    {
        Tail t = make_tail(5);
        Tail dropped = t.split_after(t.head(), 1);
        CHECK(t.size() == 1 && t.head() == t.tail());
        CHECK(dropped.size() == 4 && chain_ok(t) && chain_ok(dropped));
    }

    // cut so that exactly one ribbon is dropped (the usual "last link" cut)
    {
        Tail t = make_tail(5);
        Tail::Node* cut = node_at(t, 3);
        Tail dropped = t.split_after(cut, 4);
        CHECK(t.size() == 4 && t.tail() == cut && chain_ok(t));
        CHECK(dropped.size() == 1 && dropped.head() == dropped.tail() && chain_ok(dropped));
        CHECK(dropped.head()->value.index == 4);
    }

    // nothing to cut: the tail node, a null node, or a keep_count out of range
    {
        Tail t = make_tail(4);
        CHECK(t.split_after(t.tail(), 4).empty());
        CHECK(t.split_after(nullptr, 0).empty());
        CHECK(t.split_after(node_at(t, 1), 0).empty());
        CHECK(t.split_after(node_at(t, 1), 9).empty());
        CHECK(t.size() == 4 && chain_ok(t));   // list unchanged
    }

    // copy / move / assign / self-assign
    {
        Tail t = make_tail(4);
        Tail copy(t);
        copy.head()->value.points = -1;
        CHECK(t.head()->value.points == 0 && chain_ok(copy) && copy.size() == 4);

        Tail moved(std::move(copy));
        CHECK(moved.size() == 4 && chain_ok(moved));
        CHECK(copy.size() == 0 && copy.head() == nullptr && copy.tail() == nullptr);

        Tail a;
        a = t;
        CHECK(a.size() == 4 && chain_ok(a));
        a = make_tail(2);
        CHECK(a.size() == 2 && chain_ok(a));

        Tail& alias = a;
        a = alias;
        CHECK(a.size() == 2 && chain_ok(a));
    }
    CHECK(dsa::live_allocations() == base);
}

// --------------------------------------------------------------------- Queue

static void test_queue() {
    const std::size_t base = dsa::live_allocations();
    {
        Queue<int> q;
        int out = -1;
        CHECK(q.empty() && q.size() == 0);
        CHECK(!q.dequeue(out) && out == -1);   // empty: nothing taken, out untouched

        q.enqueue(1); q.enqueue(2); q.enqueue(3);
        CHECK(q.size() == 3 && q.front() == 1);
        CHECK(q.at(0) == 1 && q.at(2) == 3);
        CHECK(q.dequeue(out) && out == 1);
        CHECK(q.size() == 2 && q.front() == 2 && q.at(1) == 3);
    }

    // wrap-around, then growth while wrapped
    {
        Queue<int> w;
        int out = 0;
        for (int i = 0; i < 6; ++i) w.enqueue(i);
        for (int i = 0; i < 5; ++i) CHECK(w.dequeue(out) && out == i);   // leaves [5], head moved
        for (int i = 6; i <= 12; ++i) w.enqueue(i);                       // 8 items, full and wrapped
        CHECK(w.size() == 8 && w.capacity() == 8);
        w.enqueue(13);                                                    // grow with wrapped data
        CHECK(w.size() == 9 && w.capacity() == 16);
        for (std::size_t i = 0; i < w.size(); ++i) CHECK(w.at(i) == 5 + static_cast<int>(i));
        CHECK(w.total_enqueued() == 14);
        for (int i = 5; i <= 13; ++i) CHECK(w.dequeue(out) && out == i);
        CHECK(w.empty());
    }

    // copy / move / assign / self-assign
    {
        Queue<int> q;
        int out = 0;
        for (int i = 0; i < 5; ++i) q.enqueue(i);
        q.dequeue(out);                         // head offset, so copy must unwrap
        Queue<int> copy(q);
        copy.enqueue(100);
        CHECK(q.size() == 4 && copy.size() == 5 && copy.at(0) == 1 && copy.at(4) == 100);

        Queue<int> moved(std::move(copy));
        CHECK(moved.size() == 5 && copy.size() == 0 && copy.empty());
        copy.enqueue(7);                        // moved-from is still usable
        CHECK(copy.size() == 1 && copy.front() == 7);

        Queue<int> a;
        a = q;
        CHECK(a.size() == 4 && a.front() == 1);
        a = std::move(moved);
        CHECK(a.size() == 5 && a.at(4) == 100);

        Queue<int>& alias = a;
        a = alias;
        CHECK(a.size() == 5 && a.at(0) == 1 && a.at(4) == 100);
    }

    // many items
    {
        Queue<int> q;
        int out = 0;
        for (int i = 0; i < 1000; ++i) q.enqueue(i);
        for (int i = 0; i < 1000; ++i) CHECK(q.dequeue(out) && out == i);
        CHECK(q.empty());
    }
    CHECK(dsa::live_allocations() == base);
}

int main() {
    test_vectorlist();
    test_linkedlist();
    test_queue();
    CHECK(dsa::live_allocations() == 0);   // every structure is gone: zero leaks

    std::printf("%d checks, %d failed, live_allocations = %zu\n", g_checks, g_fails, dsa::live_allocations());
    return g_fails == 0 ? 0 : 1;
}
