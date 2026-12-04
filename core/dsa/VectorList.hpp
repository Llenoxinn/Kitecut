// core/dsa/VectorList.hpp - growable array (strict zero-STL, no exceptions).
// push_back is amortized O(1), operator[] is O(1), swap_remove is O(1).
//
// T should be simple data (ids, floats, small structs):
//   - T must be default constructible, because storage comes from `new T[n]`.
//   - Removed elements (pop_back, clear, swap_remove) are not destroyed; the old
//     value stays in its slot until overwritten or the list dies.
#pragma once
#include <cassert>
#include <cstddef>
#include <utility>

#include "Live.hpp"

template <typename T>
class VectorList {
private:
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
    std::size_t resize_count_ = 0;

    void grow() {
        const std::size_t new_cap = capacity_ == 0 ? 8 : capacity_ * 2;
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

    VectorList(const VectorList& o)
        : data_(o.capacity_ ? dsa::new_array<T>(o.capacity_) : nullptr),
          size_(o.size_), capacity_(o.capacity_), resize_count_(o.resize_count_) {
        for (std::size_t i = 0; i < size_; ++i) data_[i] = o.data_[i];
    }

    VectorList(VectorList&& o) noexcept
        : data_(o.data_), size_(o.size_), capacity_(o.capacity_), resize_count_(o.resize_count_) {
        o.data_ = nullptr;
        o.size_ = o.capacity_ = o.resize_count_ = 0;
    }

    // One by-value assignment covers both copy-assign and move-assign (copy-and-swap).
    VectorList& operator=(VectorList o) noexcept {
        std::swap(data_, o.data_);
        std::swap(size_, o.size_);
        std::swap(capacity_, o.capacity_);
        std::swap(resize_count_, o.resize_count_);
        return *this;
    }

    // `val` may be an element of this same list, and grow() frees the old buffer,
    // so when growing we copy/move it out first.
    void push_back(const T& val) {
        if (size_ == capacity_) {
            T copy(val);
            grow();
            data_[size_++] = std::move(copy);
            return;
        }
        data_[size_++] = val;
    }
    void push_back(T&& val) {
        if (size_ == capacity_) {
            T moved(std::move(val));
            grow();
            data_[size_++] = std::move(moved);
            return;
        }
        data_[size_++] = std::move(val);
    }

    // Returns false (and does nothing) when the list is empty.
    bool pop_back() {
        if (size_ == 0) return false;
        --size_;
        return true;
    }

    // O(1) removal that does not keep order: the last element fills the hole.
    // Returns false (and does nothing) for an index out of range.
    bool swap_remove(std::size_t idx) {
        if (idx >= size_) return false;
        if (idx != size_ - 1) data_[idx] = std::move(data_[size_ - 1]);
        --size_;
        return true;
    }

    T& operator[](std::size_t idx) {
        assert(idx < size_ && "VectorList index out of range");
        return data_[idx];
    }
    const T& operator[](std::size_t idx) const {
        assert(idx < size_ && "VectorList index out of range");
        return data_[idx];
    }

    std::size_t size() const { return size_; }
    std::size_t capacity() const { return capacity_; }
    std::size_t resize_count() const { return resize_count_; }
    bool empty() const { return size_ == 0; }
    void clear() { size_ = 0; }
};
