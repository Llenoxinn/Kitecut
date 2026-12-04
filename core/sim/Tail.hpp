// core/sim/Tail.hpp - the kite's tail: a doubly linked list of ribbons.
// Pure C++17, no engine includes (rule P2).
//
// Why a LinkedList: ribbons are only ever added at the end and the tail is cut at
// any ribbon. Each ribbon stores its index from the kite (0 = nearest), and the
// index never changes while the ribbon stays on the tail, so a cut knows how many
// ribbons it keeps without walking: LinkedList::splitAfter is O(1) (rule P5).
#pragma once
#include <cmath>

#include "../dsa/LinkedList.hpp"

struct Ribbon {
    float x = 0.0f;
    float y = 0.0f;
    int points = 1;  // 1, 2 or 3 (pink, blue, green)
    int index = 0;   // position from the kite, 0 = nearest
};

class Tail {
public:
    typedef LinkedList<Ribbon> List;
    typedef List::node Node;

    // Turn-speed multiplier for a tail of this length: 1.0 with no tail, minus
    // kDragPerRibbon per ribbon, never below kMinTurnFactor. With the default
    // 220 deg/s that is about 95 deg/s at 12 or more ribbons (spec section 6).
    static constexpr float kDragPerRibbon = 0.0475f;
    static constexpr float kMinTurnFactor = 0.43f;
    static float turn_factor(int length) {
        float f = 1.0f - kDragPerRibbon * length;
        return f < kMinTurnFactor ? kMinTurnFactor : f;
    }

private:
    List list_;
    float spacing_ = 28.0f;  // rope length between neighbours

public:
    // Add a ribbon at the end. It appears where the last ribbon is (or at the
    // anchor if the tail is empty) and the rope pulls it into place as the kite flies.
    Node *append(int points, float anchor_x, float anchor_y) {
        Ribbon r;
        r.points = points;
        r.index = list_.size();
        Node *last = list_.getTail();
        r.x = last ? last->data.x : anchor_x;
        r.y = last ? last->data.y : anchor_y;
        return list_.push_back(r);
    }

    // Follow the leader: each ribbon is pulled toward the one ahead of it (the first
    // toward the anchor) until the rope is no longer than `spacing`. A slack rope
    // stays slack. A non-finite anchor is ignored.
    void follow(float anchor_x, float anchor_y) {
        if (!std::isfinite(anchor_x) || !std::isfinite(anchor_y)) return;
        float px = anchor_x;
        float py = anchor_y;
        for (Node *p = list_.getHead(); p; p = p->next) {
            float dx = p->data.x - px;
            float dy = p->data.y - py;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d > spacing_) {
                p->data.x = px + dx / d * spacing_;
                p->data.y = py + dy / d * spacing_;
            }
            px = p->data.x;
            py = p->data.y;
        }
    }

    // Cut right after `w`: it stays, every ribbon behind it moves to `dropped`
    // (the decoy). O(1). Returns false if nothing was cut (w is nullptr or the last ribbon).
    // `w` MUST be a ribbon of this tail (from node_at or a hit test on list()),
    // never one from a decoy or another tail: the list cannot check ownership
    // without walking. Debug builds catch a wrong node with an assert.
    bool cut_after(Node *w, List &dropped) {
        return list_.splitAfter(w, w ? w->data.index + 1 : 0, dropped);
    }

    // What Space does: cut after the middle ribbon, so the back half drops.
    // Finding the middle walks half the tail (at most ~14 ribbons); the cut is O(1).
    bool cut_middle(List &dropped) {
        if (list_.size() < 2) return false;
        return cut_after(node_at((list_.size() - 1) / 2), dropped);
    }

    // The ribbon at `index` (0 = nearest the kite), or nullptr. O(n) walk.
    Node *node_at(int index) const {
        if (index < 0) return nullptr;
        Node *p = list_.getHead();
        for (int i = 0; p && i < index; i++) p = p->next;
        return p;
    }

    void clear() { list_.clear(); }
    int length() const { return list_.size(); }
    float spacing() const { return spacing_; }
    const List &list() const { return list_; }
};
