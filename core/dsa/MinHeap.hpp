// core/dsa/MinHeap.hpp - array-based binary min-heap, after the course's TrackedMinHeap.
// items[1..size] holds the heap (slot 0 is unused), so for a node at curr:
// parent = curr / 2, children = curr * 2 and curr * 2 + 1. The smallest item is
// always at items[1].
//   insert      O(log n)   (heapifyUp)
//   extractMin  O(log n)   (minHeapify)
//   getMin      O(1)
// T needs operator< (rival targets compare by cost). No heap memory: a fixed array.
#pragma once

template <class T>
class MinHeap {
public:
    static const int MAX = 64;  // slot 0 unused, so MAX - 1 items fit

private:
    T items[MAX];
    int size;

    // heapifyUp: move the item at curr up while it is smaller than its parent.
    void heapifyUp(int curr) {
        T x = items[curr];
        while (curr / 2 > 0 && x < items[curr / 2]) {
            items[curr] = items[curr / 2];
            curr = curr / 2;
        }
        items[curr] = x;
    }

    // minHeapify: move the item at curr down while a child is smaller.
    void minHeapify(int curr) {
        T x = items[curr];
        while (curr * 2 <= size) {
            int s = curr * 2;                                   // left child
            if (s + 1 <= size && items[s + 1] < items[s]) s++;  // right child is smaller
            if (items[s] < x) {
                items[curr] = items[s];
                curr = s;
            } else {
                break;
            }
        }
        items[curr] = x;
    }

public:
    MinHeap() { size = 0; }

    int getSize() const { return size; }
    bool empty() const { return size == 0; }
    bool full() const { return size >= MAX - 1; }

    // Returns false (and adds nothing) when the heap is full.
    bool insert(const T &x) {
        if (size >= MAX - 1) return false;
        items[++size] = x;
        heapifyUp(size);
        return true;
    }

    // Takes the smallest item into `out`. Returns false (out unchanged) when empty.
    bool extractMin(T &out) {
        if (size == 0) return false;
        out = items[1];
        items[1] = items[size];
        size--;
        if (size > 0) minHeapify(1);
        return true;
    }

    T getMin() const { return items[1]; }  // caller checks !empty()
};
