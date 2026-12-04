// core/dsa/VectorList.hpp - growable array (strict zero-STL).
// push_back is amortized O(1), operator[] is O(1), swap_remove is O(1).
//
// Element requirements (T should be simple data such as ids, floats or small structs):
//   - T must be default constructible, because storage comes from `new T[n]`.
//   - Removed elements (pop_back, clear, swap_remove) are not destroyed; the old
//     value stays in its slot until overwritten or the list dies.
//   - T's move must not throw: grow() moves every element into a new block and
//     does not roll back if one of those moves throws.
#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "Live.hpp"

template <typename T>
class VectorList {
private:
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
    std::size_t resize_count_ = 0;

    void grow(std::size_t new_cap) {
        T* next = dsa::new_array<T>(new_cap);
        for (std::size_t i = 0; i < size_; ++i) next[i] = std::move(data_[i]);
        dsa::delete_array(data_);
        data_ = next;
        capacity_ = new_cap;
        ++resize_count_;
    }

public:
    VectorList() = default;
    ~VectorList() { dsa::delete_array(data_); }

    // Delegates to the default constructor first, so if copying an element
    // throws, this object already counts as built and its destructor frees the block.
    VectorList(const VectorList& o) : VectorList() {
        if (o.capacity_ == 0) return;
        data_ = dsa::new_array<T>(o.capacity_);
        capacity_ = o.capacity_;
        for (std::size_t i = 0; i < o.size_; ++i) data_[i] = o.data_[i];
        size_ = o.size_;
        resize_count_ = o.resize_count_;
    }

    VectorList(VectorList&& o) noexcept
        : data_(o.data_), size_(o.size_), capacity_(o.capacity_), resize_count_(o.resize_count_) {
        o.data_ = nullptr;
        o.size_ = o.capacity_ = o.resize_count_ = 0;
    }

    // One by-value assignment covers both copy-assign (copy, then swap) and
    // move-assign (move-construct the parameter, then swap).
    VectorList& operator=(VectorList o) noexcept {
        std::swap(data_, o.data_);
        std::swap(size_, o.size_);
        std::swap(capacity_, o.capacity_);
        std::swap(resize_count_, o.resize_count_);
        return *this;
    }

    void push_back(const T& val) {
        if (size_ == capacity_) {
            T copy(val);  // val may live inside our buffer, which grow() frees
            grow(capacity_ == 0 ? 8 : capacity_ * 2);
            data_[size_++] = std::move(copy);
            return;
        }
        data_[size_++] = val;
    }
    void push_back(T&& val) {
        if (size_ == capacity_) {
            T moved(std::move(val));  // val may live inside our buffer, which grow() frees
            grow(capacity_ == 0 ? 8 : capacity_ * 2);
            data_[size_++] = std::move(moved);
            return;
        }
        data_[size_++] = std::move(val);
    }

    void pop_back() {
        if (size_ == 0) throw std::out_of_range("VectorList empty");
        --size_;
    }

    // O(1) removal that does not keep order: the last element fills the hole.
    void swap_remove(std::size_t idx) {
        if (idx >= size_) throw std::out_of_range("VectorList index out of bounds");
        if (idx != size_ - 1) data_[idx] = std::move(data_[size_ - 1]);
        --size_;
    }

    T& operator[](std::size_t idx) { return data_[idx]; }
    const T& operator[](std::size_t idx) const { return data_[idx]; }
    T& at(std::size_t idx) {
        if (idx >= size_) throw std::out_of_range("VectorList index out of bounds");
        return data_[idx];
    }

    std::size_t size() const { return size_; }
    std::size_t capacity() const { return capacity_; }
    std::size_t resize_count() const { return resize_count_; }
    bool empty() const { return size_ == 0; }
    void clear() { size_ = 0; }
};
