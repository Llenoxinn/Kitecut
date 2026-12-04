// core/dsa/VectorList.hpp - a growable array ("vector list"), after the course's IntVector.
// Invariant: 0 <= n <= cap and the list is a[0..n-1].
//   push_back  amortised O(1)   (doubles the array when full)
//   get / set  O(1)
//   removeSwap O(1)             (order not kept: the last item fills the hole)
//   remove     O(n)             (order kept: shifts the rest left)
#pragma once
#include "Live.hpp"

template <class T>
class VectorList {
    T *a;          // the backing array (heap)
    int cap;       // its length
    int n;         // number of list items
    int resizes;   // how many times the array grew (shown in the F3 overlay)

    // resize: allocate a new array of length max(1, 2n) and copy the n items. O(n).
    void resize() {
        int newCap = (2 * n > 1) ? 2 * n : 1;
        T *b = new T[newCap];
        ++dsa::live_allocations();
        for (int i = 0; i < n; i++) b[i] = a[i];
        if (a) {
            delete[] a;
            --dsa::live_allocations();
        }
        a = b;
        cap = newCap;
        resizes++;
    }

public:
    VectorList() { a = nullptr; cap = 0; n = 0; resizes = 0; }

    ~VectorList() {
        if (a) {
            delete[] a;
            --dsa::live_allocations();
        }
    }

    // Copying makes a deep copy (its own array). Assigning one list to another is not allowed.
    VectorList(const VectorList &other) {
        a = nullptr; cap = 0; n = 0; resizes = 0;
        for (int i = 0; i < other.n; i++) push_back(other.a[i]);
    }
    VectorList &operator=(const VectorList &) = delete;

    int size() const { return n; }
    int capacity() const { return cap; }
    int resizeCount() const { return resizes; }
    bool empty() const { return n == 0; }

    T &get(int i) { return a[i]; }               // O(1); caller checks 0 <= i < n
    const T &get(int i) const { return a[i]; }
    void set(int i, const T &x) { a[i] = x; }    // O(1)

    void push_back(const T &x) {
        T copy = x;                              // x may live inside a[], which resize() frees
        if (n + 1 > cap) resize();               // full: double the array
        a[n] = copy;
        n++;
    }

    // Returns false when the list is empty.
    bool pop_back() {
        if (n == 0) return false;
        n--;
        return true;
    }

    // remove(i): delete position i, shifting a[i+1..n-1] left. Keeps order. O(n).
    bool remove(int i) {
        if (i < 0 || i >= n) return false;
        for (int j = i; j < n - 1; j++) a[j] = a[j + 1];
        n--;
        return true;
    }

    // removeSwap(i): delete position i by moving the LAST item into it. O(1),
    // but the order changes. Used for pools where order does not matter.
    bool removeSwap(int i) {
        if (i < 0 || i >= n) return false;
        a[i] = a[n - 1];
        n--;
        return true;
    }

    void clear() { n = 0; }
};
