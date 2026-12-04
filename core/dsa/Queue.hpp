// core/dsa/Queue.hpp - FIFO queue on a circular buffer (strict zero-STL).
// enqueue and dequeue are O(1) (amortized for enqueue when the buffer doubles).
// at(i) is a read-only peek at the i-th item from the front (for the gust HUD).
#pragma once
#include <cstddef>
#include <stdexcept>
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

    void grow(std::size_t new_cap) {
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

    // Delegates to the default constructor first, so if copying an element
    // throws, this object already counts as built and its destructor frees the block.
    Queue(const Queue& o) : Queue() {
        if (o.cap_ == 0) return;
        buf_ = dsa::new_array<T>(o.cap_);
        cap_ = o.cap_;
        for (std::size_t i = 0; i < o.size_; ++i) buf_[i] = o.buf_[(o.head_ + i) % o.cap_];
        size_ = o.size_;
        total_enqueued_ = o.total_enqueued_;
    }

    Queue(Queue&& o) noexcept
        : buf_(o.buf_), cap_(o.cap_), head_(o.head_), size_(o.size_), total_enqueued_(o.total_enqueued_) {
        o.buf_ = nullptr;
        o.cap_ = o.head_ = o.size_ = o.total_enqueued_ = 0;
    }

    // By-value assignment covers copy-assign and move-assign (see VectorList).
    Queue& operator=(Queue o) noexcept {
        std::swap(buf_, o.buf_);
        std::swap(cap_, o.cap_);
        std::swap(head_, o.head_);
        std::swap(size_, o.size_);
        std::swap(total_enqueued_, o.total_enqueued_);
        return *this;
    }

    void enqueue(T v) {
        if (size_ == cap_) grow(cap_ == 0 ? 8 : cap_ * 2);
        buf_[(head_ + size_) % cap_] = std::move(v);
        ++size_;
        ++total_enqueued_;
    }

    T dequeue() {
        if (size_ == 0) throw std::out_of_range("Queue empty");
        T v = std::move(buf_[head_]);
        head_ = (head_ + 1) % cap_;
        --size_;
        return v;
    }

    const T& front() const {
        if (size_ == 0) throw std::out_of_range("Queue empty");
        return buf_[head_];
    }

    const T& at(std::size_t i) const {
        if (i >= size_) throw std::out_of_range("Queue index out of bounds");
        return buf_[(head_ + i) % cap_];
    }

    std::size_t size() const { return size_; }
    std::size_t capacity() const { return cap_; }
    std::size_t total_enqueued() const { return total_enqueued_; }
    bool empty() const { return size_ == 0; }
};
