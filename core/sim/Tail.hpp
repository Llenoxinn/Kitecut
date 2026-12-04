// core/sim/Tail.hpp - the kite's tail: a doubly linked list of ribbons.
// Pure C++17, no engine includes (rule P2).
//
// Why a LinkedList: ribbons are only ever added at the end and the tail is cut at
// any ribbon. Each ribbon stores its index from the kite (0 = nearest), and the
// index never changes while the ribbon stays on the tail, so a cut knows how many
// ribbons it keeps without walking: LinkedList::split_after is O(1) (rule P5).
#pragma once
#include <cmath>
#include <cstddef>

#include "../dsa/LinkedList.hpp"

struct Ribbon {
    float x = 0.0f;
    float y = 0.0f;
    int points = 1;         // 1, 2 or 3 (pink, blue, green)
    std::size_t index = 0;  // position from the kite, 0 = nearest
};

class Tail {
public:
    using List = LinkedList<Ribbon>;
    using Node = List::Node;

    // Turn-speed multiplier for a tail of this length: 1.0 with no tail, minus
    // kDragPerRibbon per ribbon, never below kMinTurnFactor. With the default
    // 220 deg/s that is about 95 deg/s at 12 or more ribbons (spec section 6).
    static constexpr float kDragPerRibbon = 0.0475f;
    static constexpr float kMinTurnFactor = 0.43f;
    static float turn_factor(std::size_t length) {
        const float f = 1.0f - kDragPerRibbon * static_cast<float>(length);
        return f < kMinTurnFactor ? kMinTurnFactor : f;
    }

private:
    List list_;
    float spacing_ = 28.0f;  // rope length between neighbours

public:
    // Add a ribbon at the end. It appears where the last ribbon is (or at the
    // anchor if the tail is empty) and the rope pulls it into place as the kite flies.
    Node* append(int points, float anchor_x, float anchor_y) {
        Ribbon r;
        r.points = points;
        r.index = list_.size();
        if (list_.tail()) {
            r.x = list_.tail()->value.x;
            r.y = list_.tail()->value.y;
        } else {
            r.x = anchor_x;
            r.y = anchor_y;
        }
        return list_.push_back(r);
    }

    // Follow the leader: each ribbon is pulled toward the one ahead of it (the first
    // toward the anchor) until the rope is no longer than `spacing`. A slack rope
    // stays slack. A non-finite anchor is ignored.
    void follow(float anchor_x, float anchor_y) {
        if (!std::isfinite(anchor_x) || !std::isfinite(anchor_y)) return;
        float px = anchor_x;
        float py = anchor_y;
        for (Node* n = list_.head(); n; n = n->next) {
            const float dx = n->value.x - px;
            const float dy = n->value.y - py;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d > spacing_) {
                n->value.x = px + dx / d * spacing_;
                n->value.y = py + dy / d * spacing_;
            }
            px = n->value.x;
            py = n->value.y;
        }
    }

    // Cut right after `node`: it stays, everything behind it is returned as its own
    // list (the decoy). O(1). nullptr or the last ribbon drop nothing.
    // `node` MUST be a ribbon of this tail (from node_at or a hit test on list()),
    // never one from a decoy or another tail: the list cannot check ownership
    // without walking. Debug builds catch a wrong node with an assert; release
    // builds would corrupt both lists.
    List cut_after(Node* node) {
        return list_.split_after(node, node ? node->value.index + 1 : 0);
    }

    // What Space does: cut after the middle ribbon, so the back half drops.
    // Finding the middle walks half the tail (at most ~14 ribbons); the cut is O(1).
    List cut_middle() {
        if (list_.size() < 2) return List{};
        return cut_after(node_at((list_.size() - 1) / 2));
    }

    // The ribbon at `index` (0 = nearest the kite), or nullptr. O(n) walk.
    Node* node_at(std::size_t index) const {
        Node* n = list_.head();
        while (n && index > 0) {
            n = n->next;
            --index;
        }
        return n;
    }

    void clear() { list_.clear(); }
    std::size_t length() const { return list_.size(); }
    float spacing() const { return spacing_; }
    const List& list() const { return list_; }
};
