// tests/dsa_test.cpp - tests for core/dsa/{VectorList,LinkedList,Queue,MinHeap}.hpp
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
#include "../core/dsa/MinHeap.hpp"

static int g_checks = 0;
static int g_fails = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) { ++g_fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

// ---------------------------------------------------------------- VectorList

static void test_vectorlist() {
    const int base = dsa::live_allocations();
    {
        VectorList<int> v;
        CHECK(v.empty() && v.capacity() == 0);
        CHECK(!v.pop_back());                 // empty: nothing to pop

        for (int i = 0; i < 9; ++i) v.push_back(i);
        CHECK(v.size() == 9);
        CHECK(v.capacity() == 16);            // 1 -> 2 -> 4 -> 8 -> 16 (doubles when full)
        CHECK(v.resizeCount() == 5);
        CHECK(v.get(0) == 0 && v.get(8) == 8);
        CHECK(dsa::live_allocations() == base + 1);   // one array at a time, the old one freed

        v.set(4, 40);
        CHECK(v.get(4) == 40);
        v.set(4, 4);

        CHECK(v.pop_back());                  // [0..7]
        CHECK(v.size() == 8);

        CHECK(v.removeSwap(0));               // [7,1,2,3,4,5,6]   O(1): last item fills the hole
        CHECK(v.size() == 7 && v.get(0) == 7 && v.get(1) == 1 && v.get(6) == 6);
        CHECK(v.removeSwap(6));               // remove last: [7,1,2,3,4,5]
        CHECK(v.size() == 6 && v.get(0) == 7 && v.get(5) == 5);
        CHECK(!v.removeSwap(6) && !v.removeSwap(-1) && v.size() == 6);   // out of range: nothing

        CHECK(v.remove(1));                   // [7,2,3,4,5]   O(n): order kept
        CHECK(v.size() == 5 && v.get(0) == 7 && v.get(1) == 2 && v.get(4) == 5);
        CHECK(!v.remove(5) && v.size() == 5);

        VectorList<int> copy(v);              // deep copy: its own array
        copy.set(0, 999);
        CHECK(v.get(0) == 7 && copy.get(0) == 999 && copy.size() == v.size());
        CHECK(dsa::live_allocations() == base + 2);

        v.clear();
        CHECK(v.empty() && v.capacity() == 16);
    }
    CHECK(dsa::live_allocations() == base);

    // push_back of an element of the same full list (the array moves under it)
    {
        VectorList<std::string> s;
        for (int i = 0; i < 8; ++i) s.push_back(std::string(40, static_cast<char>('a' + i)));
        CHECK(s.size() == 8 && s.capacity() == 8);
        s.push_back(s.get(0));
        CHECK(s.size() == 9 && s.get(8) == std::string(40, 'a') && s.get(0) == std::string(40, 'a'));
    }
    CHECK(dsa::live_allocations() == base);
}
// ---------------------------------------------------------------- LinkedList

struct Ribbon { int index; int points; };
typedef LinkedList<Ribbon> Tail;
typedef Tail::node Node;

static void make_tail(Tail &t, int n) {
    for (int i = 0; i < n; ++i) t.push_back(Ribbon{i, i * 10});
}

static Node *node_at(const Tail &l, int i) {
    Node *p = l.getHead();
    while (i-- > 0) p = p->next;
    return p;
}

// Every prev/next link agrees, ends are null, and size matches a real walk.
static bool chain_ok(const Tail &l) {
    int n = 0;
    Node *prev = nullptr;
    for (Node *p = l.getHead(); p; p = p->next) {
        if (p->prev != prev) return false;
        prev = p;
        ++n;
    }
    if (prev != l.getTail()) return false;
    return n == l.size();
}

static void test_linkedlist() {
    const int base = dsa::live_allocations();

    // push_back
    {
        Tail t;
        CHECK(t.empty() && t.getHead() == nullptr && t.getTail() == nullptr);
        make_tail(t, 5);
        CHECK(t.size() == 5 && chain_ok(t) && !t.empty());
        CHECK(t.getHead()->data.index == 0 && t.getTail()->data.index == 4);
        CHECK(dsa::live_allocations() == base + 5);
    }
    CHECK(dsa::live_allocations() == base);

    // splitAfter in the middle; keepCount comes from the stored ribbon index
    {
        Tail t, dropped;
        make_tail(t, 6);
        Node *cut = node_at(t, 2);
        CHECK(t.splitAfter(cut, cut->data.index + 1, dropped));
        CHECK(t.size() == 3 && dropped.size() == 3);
        CHECK(chain_ok(t) && chain_ok(dropped));
        CHECK(t.getTail() == cut && cut->next == nullptr);
        CHECK(dropped.getHead()->data.index == 3 && dropped.getTail()->data.index == 5);
        CHECK(dropped.getHead()->prev == nullptr);
        CHECK(dsa::live_allocations() == base + 6);   // nothing allocated or freed by the cut

        t.push_back(Ribbon{99, 0});                   // the kept part is still appendable
        CHECK(t.size() == 4 && chain_ok(t));
        CHECK(t.getTail()->data.index == 99 && t.getTail()->prev == cut);
    }
    CHECK(dsa::live_allocations() == base);           // both lists freed their own nodes

    // cut after the first node, and a cut that drops exactly one node
    {
        Tail t, d;
        make_tail(t, 5);
        CHECK(t.splitAfter(t.getHead(), 1, d));
        CHECK(t.size() == 1 && t.getHead() == t.getTail() && d.size() == 4 && chain_ok(d));

        Tail u, e;
        make_tail(u, 5);
        CHECK(u.splitAfter(node_at(u, 3), 4, e));
        CHECK(u.size() == 4 && e.size() == 1 && e.getHead() == e.getTail() && e.getHead()->data.index == 4);
    }

    // splitAfter empties `out` first (no leak if it already held nodes)
    {
        Tail t, out;
        make_tail(t, 4);
        make_tail(out, 3);
        CHECK(t.splitAfter(node_at(t, 1), 2, out));
        CHECK(out.size() == 2 && chain_ok(out) && out.getHead()->data.index == 2);
        CHECK(dsa::live_allocations() == base + 4);
    }
    CHECK(dsa::live_allocations() == base);

    // nothing to cut: the tail node, a null node, or keepCount out of range
    {
        Tail t, out;
        make_tail(t, 4);
        CHECK(!t.splitAfter(t.getTail(), 4, out));
        CHECK(!t.splitAfter(nullptr, 0, out));
        CHECK(!t.splitAfter(node_at(t, 1), 0, out));
        CHECK(!t.splitAfter(node_at(t, 1), 9, out));
        CHECK(t.size() == 4 && chain_ok(t) && out.empty());   // nothing changed
    }

    // remove(w) in O(1): middle, head, tail
    {
        Tail t;
        make_tail(t, 5);
        t.remove(node_at(t, 2));
        CHECK(t.size() == 4 && chain_ok(t) && node_at(t, 2)->data.index == 3);
        t.remove(t.getHead());
        t.remove(t.getTail());
        CHECK(t.size() == 2 && chain_ok(t) && t.getHead()->data.index == 1 && t.getTail()->data.index == 3);
        CHECK(dsa::live_allocations() == base + 2);
    }
    CHECK(dsa::live_allocations() == base);

    // copy makes new nodes
    {
        Tail t;
        make_tail(t, 4);
        Tail copy(t);
        copy.getHead()->data.points = -1;
        CHECK(t.getHead()->data.points == 0 && chain_ok(copy) && copy.size() == 4);
        CHECK(dsa::live_allocations() == base + 8);
    }
    CHECK(dsa::live_allocations() == base);
}
// --------------------------------------------------------------------- Queue

static void test_queue() {
    const int base = dsa::live_allocations();
    {
        Queue<int> q;
        CHECK(q.empty() && q.size() == 0 && !q.full());
        CHECK(!q.dequeue());                    // empty: nothing to remove

        q.enqueue(1); q.enqueue(2); q.enqueue(3);
        CHECK(q.size() == 3 && q.front() == 1 && q.rear() == 3);
        CHECK(q.peek(0) == 1 && q.peek(2) == 3);
        CHECK(q.dequeue() && q.front() == 2 && q.size() == 2);
        CHECK(dsa::live_allocations() == base);  // a fixed array: no heap at all
    }

    // fill to MAX, refuse one more, then wrap around the end of the array
    {
        Queue<int> w;
        for (int i = 0; i < Queue<int>::MAX; ++i) CHECK(w.enqueue(i));
        CHECK(w.full() && !w.enqueue(99) && w.size() == Queue<int>::MAX);
        for (int i = 0; i < 10; ++i) CHECK(w.front() == i && w.dequeue());
        for (int i = 100; i < 110; ++i) CHECK(w.enqueue(i));     // these land at the start of the array
        CHECK(w.full());
        for (int i = 0; i < w.size(); ++i) {
            const int expect = i < 6 ? 10 + i : 100 + (i - 6);
            CHECK(w.peek(i) == expect);
        }
        CHECK(w.rear() == 109);
        CHECK(w.totalEnqueued() == Queue<int>::MAX + 10);
    }

    // copy is a separate queue
    {
        Queue<int> q;
        q.enqueue(1); q.enqueue(2);
        Queue<int> copy(q);
        copy.dequeue();
        copy.enqueue(7);
        CHECK(q.size() == 2 && q.front() == 1 && copy.front() == 2 && copy.rear() == 7);
    }

    // many items through a small queue (keeps wrapping)
    {
        Queue<int> q;
        bool ok = true;
        for (int i = 0; i < 1000; ++i) {
            ok = ok && q.enqueue(i);
            if (q.size() == 5) { ok = ok && q.front() == i - 4 && q.dequeue(); }
        }
        CHECK(ok && q.size() == 4 && q.front() == 996);
    }
    CHECK(dsa::live_allocations() == base);
}
// ------------------------------------------------------------------- MinHeap

struct Target { float cost; int id; };
static bool operator<(const Target &a, const Target &b) { return a.cost < b.cost; }

static void test_minheap() {
    const int base = dsa::live_allocations();
    {
        MinHeap<int> h;
        int out = -1;
        CHECK(h.empty() && h.getSize() == 0);
        CHECK(!h.extractMin(out) && out == -1);   // empty: nothing to take

        const int vals[] = {40, -10, 25, 7, -25, 12, 7};
        for (int v : vals) CHECK(h.insert(v));
        CHECK(h.getSize() == 7 && h.getMin() == -25);

        const int sorted[] = {-25, -10, 7, 7, 12, 25, 40};
        bool ok = true;
        for (int s : sorted) ok = ok && h.extractMin(out) && out == s;   // smallest first, every time
        CHECK(ok && h.empty());
        CHECK(dsa::live_allocations() == base);   // a fixed array: no heap memory
    }

    // fill to capacity (slot 0 is unused, so MAX - 1 items fit), then refuse one more
    {
        MinHeap<int> h;
        for (int i = 0; i < MinHeap<int>::MAX - 1; ++i) CHECK(h.insert(1000 - i));
        CHECK(h.full() && !h.insert(5));
        CHECK(h.getMin() == 1000 - (MinHeap<int>::MAX - 2));
    }

    // many values in a scrambled order come out sorted
    {
        MinHeap<int> h;
        for (int i = 0; i < 50; ++i) h.insert((i * 37) % 50);
        int out = 0, prev = -1;
        bool ok = true;
        while (h.extractMin(out)) { ok = ok && out >= prev; prev = out; }
        CHECK(ok && prev == 49);
    }

    // works on structs that define operator< (rival targets: cheapest first)
    {
        MinHeap<Target> h;
        h.insert(Target{3.5f, 1});
        h.insert(Target{0.5f, 2});
        h.insert(Target{2.0f, 3});
        Target t{};
        CHECK(h.extractMin(t) && t.id == 2);
        CHECK(h.extractMin(t) && t.id == 3);
        MinHeap<Target> copy(h);                  // a copy is a separate heap
        CHECK(copy.extractMin(t) && t.id == 1 && h.getSize() == 1 && copy.empty());
    }
}

int main() {
    test_vectorlist();
    test_linkedlist();
    test_queue();
    test_minheap();
    CHECK(dsa::live_allocations() == 0);   // every structure is gone: zero leaks

    std::printf("%d checks, %d failed, live_allocations = %d\n", g_checks, g_fails, dsa::live_allocations());
    return g_fails == 0 ? 0 : 1;
}
