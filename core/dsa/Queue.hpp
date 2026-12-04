// core/dsa/Queue.hpp - FIFO queue on a circular buffer (strict zero-STL, no exceptions).
// enqueue and dequeue are O(1) (amortized for enqueue when the buffer doubles).
// at(i) is a read-only peek at the i-th item from the front (for the gust HUD).
// T must be default constructible (storage comes from `new T[n]`).
#pragma once
#include <cassert>
#include <cstddef>
#include <utility>

#include "Live.hpp"

template <typename T>
class Queue {
private:
    T* buf_ = nullptr;
    std::size_t cap_ = 0;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
    std::size_t total_enqueued_ = 0;

    void grow() {
        const std::size_t new_cap = cap_ == 0 ? 8 : cap_ * 2;
        T* next = dsa::new_array<T>(new_cap);
        for (std::size_t i = 0; i < size_; ++i) next[i] = std::move(buf_[(head_ + i) % cap_]);
        dsa::delete_array(buf_);
        buf_ = next;
        cap_ = new_cap;
        head_ = 0;
    }

public:
    Queue() = default;
    ~Queue() { dsa::delete_array(buf_); }

    Queue(const Queue& o)
        : buf_(o.cap_ ? dsa::new_array<T>(o.cap_) : nullptr),
          cap_(o.cap_), head_(0), size_(o.size_), total_enqueued_(o.total_enqueued_) {
        for (std::size_t i = 0; i < size_; ++i) buf_[i] = o.buf_[(o.head_ + i) % o.cap_];
    }

    Queue(Queue&& o) noexcept
        : buf_(o.buf_), cap_(o.cap_), head_(o.head_), size_(o.size_), total_enqueued_(o.total_enqueued_) {
        o.buf_ = nullptr;
        o.cap_ = o.head_ = o.size_ = o.total_enqueued_ = 0;
    }

    // By-value assignment covers copy-assign and move-assign (copy-and-swap).
    Queue& operator=(Queue o) noexcept {
        std::swap(buf_, o.buf_);
        std::swap(cap_, o.cap_);
        std::swap(head_, o.head_);
        std::swap(size_, o.size_);
        std::swap(total_enqueued_, o.total_enqueued_);
        return *this;
    }

    void enqueue(T v) {
        if (size_ == cap_) grow();
        buf_[(head_ + size_) % cap_] = std::move(v);
        ++size_;
        ++total_enqueued_;
    }

    // Takes the front item into `out`. Returns false (and leaves `out` alone) when empty.
    bool dequeue(T& out) {
        if (size_ == 0) return false;
        out = std::move(buf_[head_]);
        head_ = (head_ + 1) % cap_;
        --size_;
        return true;
    }

    const T& front() const {
        assert(size_ > 0 && "Queue::front on an empty queue");
        return buf_[head_];
    }

    const T& at(std::size_t i) const {
        assert(i < size_ && "Queue::at index out of range");
        return buf_[(head_ + i) % cap_];
    }

    std::size_t size() const { return size_; }
    std::size_t capacity() const { return cap_; }
    std::size_t total_enqueued() const { return total_enqueued_; }
    bool empty() const { return size_ == 0; }
};
