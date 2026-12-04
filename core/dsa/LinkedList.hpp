// core/dsa/LinkedList.hpp - doubly linked list (strict zero-STL, no exceptions).
// push_back is O(1). split_after is O(1): it relinks two pointers and hands the
// cut-off chain back as its own list, so nothing is allocated, copied or freed.
#pragma once
#include <cassert>
#include <cstddef>
#include <utility>

#include "Live.hpp"

template <typename T>
class LinkedList {
public:
    struct Node {
        T value;
        Node* prev = nullptr;
        Node* next = nullptr;
        explicit Node(T v) : value(std::move(v)) {}
    };

private:
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;

    // 1-based position of `node` from the head (size_ + 1 if not found). O(n),
    // used only by the debug check in split_after.
    std::size_t position_of(const Node* node) const {
        std::size_t pos = 1;
        for (const Node* cur = head_; cur && cur != node; cur = cur->next) ++pos;
        return pos;
    }

public:
    LinkedList() = default;
    ~LinkedList() { clear(); }

    LinkedList(const LinkedList& o) {
        for (Node* cur = o.head_; cur; cur = cur->next) push_back(cur->value);
    }

    LinkedList(LinkedList&& o) noexcept : head_(o.head_), tail_(o.tail_), size_(o.size_) {
        o.head_ = o.tail_ = nullptr;
        o.size_ = 0;
    }

    // By-value assignment covers copy-assign and move-assign (copy-and-swap).
    LinkedList& operator=(LinkedList o) noexcept {
        std::swap(head_, o.head_);
        std::swap(tail_, o.tail_);
        std::swap(size_, o.size_);
        return *this;
    }

    Node* push_back(T v) {
        Node* n = new Node(std::move(v));
        ++dsa::live_allocations();
        n->prev = tail_;
        if (tail_) tail_->next = n; else head_ = n;
        tail_ = n;
        ++size_;
        return n;
    }

    // Cut the list right after `node`. `node` becomes the new tail; everything
    // after it is returned as a separate list. `keep_count` is how many nodes
    // there are from head through `node`, inclusive. The caller already knows it
    // (each ribbon stores its index), which is what keeps this O(1).
    //   - node == nullptr, node is the tail, or keep_count out of range:
    //     nothing is cut and an empty list comes back.
    //   - a keep_count that does not match node's position is a programming
    //     mistake: debug builds stop on the assert (it walks the list, O(n));
    //     release builds (NDEBUG) skip that walk and trust the caller.
    LinkedList split_after(Node* node, std::size_t keep_count) {
        LinkedList dropped;
        if (!node || !node->next) return dropped;
        if (keep_count == 0 || keep_count >= size_) return dropped;
        assert(position_of(node) == keep_count && "split_after: keep_count does not match node position");

        Node* first_dropped = node->next;
        dropped.head_ = first_dropped;
        dropped.tail_ = tail_;
        dropped.size_ = size_ - keep_count;
        first_dropped->prev = nullptr;
        node->next = nullptr;
        tail_ = node;
        size_ = keep_count;
        return dropped;
    }

    void clear() {
        while (head_) {
            Node* nxt = head_->next;
            delete head_;
            --dsa::live_allocations();
            head_ = nxt;
        }
        tail_ = nullptr;
        size_ = 0;
    }

    Node* head() const { return head_; }
    Node* tail() const { return tail_; }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
};
