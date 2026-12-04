// core/dsa/Queue.hpp - FIFO queue on a circular array, after the course's queue.
// A fixed array of MAX slots; frontPos and rearPos wrap around with % MAX, so
// enqueue and dequeue never shift items: both are O(1). No heap memory at all.
// peek(i) looks at the i-th item from the front (the gust HUD shows the next 3).
#pragma once

template <class T>
class Queue {
public:
    static const int MAX = 16;

private:
    T items[MAX];
    int count;      // how many items are queued
    int frontPos;   // index of the front item
    int rearPos;    // index of the last item
    int total;      // how many items were ever enqueued

public:
    Queue() { count = 0; frontPos = 0; rearPos = -1; total = 0; }

    int size() const { return count; }
    bool empty() const { return count == 0; }
    bool full() const { return count == MAX; }
    int totalEnqueued() const { return total; }

    // Returns false (and adds nothing) when the queue is full.
    bool enqueue(const T &x) {
        if (count == MAX) return false;
        rearPos = (rearPos + 1) % MAX;
        items[rearPos] = x;
        count++;
        total++;
        return true;
    }

    // Removes the front item. Returns false when the queue is empty.
    bool dequeue() {
        if (count == 0) return false;
        frontPos = (frontPos + 1) % MAX;
        count--;
        return true;
    }

    T front() const { return items[frontPos]; }                 // caller checks !empty()
    T rear() const { return items[rearPos]; }                   // caller checks !empty()
    T peek(int i) const { return items[(frontPos + i) % MAX]; } // caller checks 0 <= i < size()
};
