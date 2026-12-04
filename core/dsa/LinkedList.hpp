// core/dsa/LinkedList.hpp - doubly linked list, after the course's DLList.
// head is the first node, tail the last; an empty list has both = nullptr.
//   push_back   O(1)
//   remove(w)   O(1) once the node w is known
//   splitAfter  O(1): relinks two pointers and gives the rest of the list to `out`
#pragma once
#include <cassert>

#include "Live.hpp"

template <class T>
class LinkedList {
public:
    struct node {
        T data;
        node *next;
        node *prev;
    };

private:
    node *head;
    node *tail;
    int n;

    // position(w): 1-based position of w from the head. O(n); only used by the
    // debug check in splitAfter.
    int position(node *w) const {
        int pos = 1;
        for (node *p = head; p && p != w; p = p->next) pos++;
        return pos;
    }

public:
    LinkedList() { head = nullptr; tail = nullptr; n = 0; }
    ~LinkedList() { clear(); }

    // Copying makes a deep copy (new nodes). Assigning one list to another is not allowed.
    LinkedList(const LinkedList &other) {
        head = nullptr; tail = nullptr; n = 0;
        for (node *p = other.head; p; p = p->next) push_back(p->data);
    }
    LinkedList &operator=(const LinkedList &) = delete;

    int size() const { return n; }
    bool empty() const { return n == 0; }
    node *getHead() const { return head; }
    node *getTail() const { return tail; }

    // push_back(x): link a new node u after the tail. O(1).
    node *push_back(const T &x) {
        node *u = new node;
        ++dsa::live_allocations();
        u->data = x;
        u->next = nullptr;
        u->prev = tail;
        if (tail) tail->next = u;
        else head = u;
        tail = u;
        n++;
        return u;
    }

    // remove(w): make the neighbours skip w, then free it. O(1).
    void remove(node *w) {
        if (w->prev) w->prev->next = w->next;
        else head = w->next;
        if (w->next) w->next->prev = w->prev;
        else tail = w->prev;
        delete w;
        --dsa::live_allocations();
        n--;
    }

    void clear() {
        while (head) remove(head);
    }

    // splitAfter(w, keepCount, out): cut right after node w. w becomes the last
    // node; every node after it moves to `out` (which is emptied first). O(1).
    // keepCount = how many nodes from head through w (w's 1-based position).
    // The caller knows it (each ribbon stores its index), so we never walk the list.
    // Returns false and changes nothing if w is nullptr, w is the tail, or
    // keepCount is out of range. A keepCount that does not match w's position
    // is a bug: debug builds stop on the assert.
    bool splitAfter(node *w, int keepCount, LinkedList &out) {
        if (!w || !w->next || keepCount < 1 || keepCount >= n) return false;
        assert(position(w) == keepCount && "splitAfter: keepCount is not w's position");
        out.clear();
        out.head = w->next;
        out.tail = tail;
        out.n = n - keepCount;
        out.head->prev = nullptr;
        w->next = nullptr;
        tail = w;
        n = keepCount;
        return true;
    }
};
