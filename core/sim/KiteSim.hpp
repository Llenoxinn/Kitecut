// core/sim/KiteSim.hpp - the kite's flight: constant speed along a heading that
// turns with the steer input. Pure C++17: no engine includes (rule P2).
//
// Screen convention: x grows to the right, y grows downward. Heading 0 degrees
// points up the screen (negative y), 90 points right (positive x), so a positive
// steer turns clockwise as seen on screen.
#pragma once
#include <cmath>

#include <cstdint>

#include "../dsa/Queue.hpp"
#include "../dsa/VectorList.hpp"
#include "Rng.hpp"
#include "Tail.hpp"

class KiteSim {
public:
    // A ribbon drifting across the sky, waiting to be caught.
    struct Floating {
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        int points = 1;  // 1, 2 or 3
    };

    // A crosswind: pushes the kite sideways at `strength` px/s for kGustDuration seconds.
    struct Gust {
        int dir = 1;            // -1 = blows left, +1 = blows right
        float strength = 150.0f;
    };

    struct State {
        float x = 0.0f;
        float y = 0.0f;
        float heading_deg = 0.0f;  // always in [0, 360)
    };

private:
    State state_;
    float speed_ = 0.0f;           // units per second
    float turn_speed_deg_ = 220.0f;  // degrees per second at full steer, with no tail
    Tail tail_;

    float arena_w_ = 0.0f;  // 0 = no arena: free flight (used by the flight tests)
    float arena_h_ = 0.0f;

    Rng rng_;
    VectorList<Floating> floating_;  // pool of sky ribbons; despawn is O(1) removeSwap
    float spawn_timer_ = 0.0f;
    int score_ = 0;

    VectorList<Floating> decoys_;  // cut-off ribbons tumbling down (bait for rivals)
    int snips_ = 0;

    // Weather: a FIFO Queue of upcoming gusts. The HUD peeks at the front 3; the
    // front one arrives when the countdown hits 0, is dequeued and blows.
    Queue<Gust> gusts_;
    float gust_timer_ = kFirstGustDelay;  // seconds until the front gust arrives
    Gust active_;
    float active_left_ = 0.0f;           // seconds the current gust still blows
    int gusts_arrived_ = 0;

    Gust random_gust() {
        Gust g;
        g.dir = rng_.chance(0.5f) ? 1 : -1;
        g.strength = rng_.range(120.0f, 220.0f);
        return g;
    }

    void update_gusts(float dt) {
        if (!has_arena()) return;
        if (active_left_ > 0.0f) active_left_ -= dt;
        while (gusts_.size() < kGustLookahead) gusts_.enqueue(random_gust());
        gust_timer_ -= dt;
        if (gust_timer_ <= 0.0f) {
            active_ = gusts_.front();     // the front of the line arrives...
            gusts_.dequeue();             // ...and leaves the queue (O(1))
            active_left_ = kGustDuration;
            gusts_arrived_++;
            gust_timer_ += rng_.range(kGustGapMin, kGustGapMax);
            gusts_.enqueue(random_gust()); // a new one joins at the back
        }
    }

    // Turn a cut-off chain into falling decoys, one per ribbon. The cut itself was
    // O(1); this walk is O(k) over the k dropped ribbons. `dropped` frees its own
    // nodes when it goes out of scope in the caller.
    int drop_into_decoys(const Tail::List& dropped) {
        int count = 0;
        for (Tail::Node* p = dropped.getHead(); p; p = p->next) {
            Floating d;
            d.x = p->data.x;
            d.y = p->data.y;
            d.vx = rng_.range(-40.0f, 40.0f);
            d.vy = rng_.range(-30.0f, 10.0f);
            d.points = p->data.points;
            if (decoys_.size() < kMaxDecoys) decoys_.push_back(d);  // past the cap, it just vanishes
            count++;
        }
        if (count > 0) snips_++;
        return count;
    }

    void update_decoys(float dt) {
        for (int i = decoys_.size() - 1; i >= 0; i--) {
            Floating& d = decoys_.get(i);
            d.vy += kDecoyGravity * dt;
            d.x += d.vx * dt;
            d.y += d.vy * dt;
            if (has_arena() && d.y > arena_h_ + kDespawnPad) decoys_.removeSwap(i);
        }
    }

    // A sky ribbon within kCatchRadius of the kite joins the tail and scores
    // points x the new tail length (a long tail multiplies the score).
    void catch_floating() {
        const float r2 = kCatchRadius * kCatchRadius;
        for (int i = floating_.size() - 1; i >= 0; i--) {
            const Floating& r = floating_.get(i);
            const float dx = r.x - state_.x;
            const float dy = r.y - state_.y;
            if (dx * dx + dy * dy <= r2) {
                add_ribbon(r.points);
                score_ += r.points * tail_.length();
                floating_.removeSwap(i);
            }
        }
    }

    void spawn_random() {
        const bool from_left = rng_.chance(0.5f);
        const float x = from_left ? -40.0f : arena_w_ + 40.0f;
        const float y = rng_.range(arena_h_ * 0.1f, arena_h_ * 0.6f);
        const float vx = (from_left ? 1.0f : -1.0f) * rng_.range(60.0f, 140.0f);
        const float vy = rng_.range(-15.0f, 15.0f);
        const float roll = rng_.unit();
        const int points = roll < 0.6f ? 1 : (roll < 0.9f ? 2 : 3);  // 60 % pink, 30 % blue, 10 % green
        spawn_ribbon(x, y, vx, vy, points);
    }

    void update_floating(float dt) {
        if (!has_arena()) return;
        spawn_timer_ += dt;
        while (spawn_timer_ >= kSpawnInterval) {
            spawn_timer_ -= kSpawnInterval;
            spawn_random();
        }
        // Walk backwards: removeSwap moves the last ribbon into slot i, and that
        // one has already been visited.
        for (int i = floating_.size() - 1; i >= 0; i--) {
            Floating& r = floating_.get(i);
            r.x += r.vx * dt;
            r.y += r.vy * dt;
            if (r.x < -kDespawnPad || r.x > arena_w_ + kDespawnPad ||
                r.y < -kDespawnPad || r.y > arena_h_ + kDespawnPad) {
                floating_.removeSwap(i);
            }
        }
    }

    static constexpr float kTailAnchorBack = 24.0f;  // the tail hangs this far behind the kite's centre
    static constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

    static float wrap_deg(float deg) {
        float w = std::fmod(deg, 360.0f);
        if (w < 0.0f) w += 360.0f;
        if (w >= 360.0f) w = 0.0f;  // a tiny negative value can round up to exactly 360
        return w;
    }

public:
    // How close to an arena edge (or the roofline at the bottom) the kite may get
    // before the arena takes over the steering and turns it back toward the middle.
    static constexpr float kArenaMargin = 60.0f;

    static constexpr float kSpawnInterval = 0.8f;       // seconds between new sky ribbons
    static constexpr int kMaxFloating = 12;     // pool cap
    static constexpr float kDespawnPad = 80.0f;         // removed this far outside the arena
    static constexpr float kCatchRadius = 50.0f;        // how close the kite must pass to catch (matches the kite art)

    int score() const { return score_; }

    static constexpr int kGustLookahead = 5;            // gusts always lined up in the queue
    static constexpr float kGustDuration = 1.5f;        // how long one gust blows
    static constexpr float kFirstGustDelay = 4.0f;      // calm start
    static constexpr float kGustGapMin = 3.5f;          // seconds between arrivals
    static constexpr float kGustGapMax = 6.5f;

    const Queue<Gust>& gusts() const { return gusts_; }
    float time_to_next_gust() const { return gust_timer_; }
    bool gust_active() const { return active_left_ > 0.0f; }
    const Gust& active_gust() const { return active_; }
    int gusts_arrived() const { return gusts_arrived_; }

    static constexpr float kDecoyGravity = 220.0f;      // decoys fall faster and faster
    static constexpr int kMaxDecoys = 32;               // pool cap (no arena means they never fall out)
    static constexpr float kPickRadius = 30.0f;         // how close a click must be to a tail ribbon

    // Space: cut after the middle ribbon. Returns how many ribbons dropped (0 = nothing cut).
    int snip() {
        Tail::List dropped;
        if (!tail_.cut_middle(dropped)) return 0;
        return drop_into_decoys(dropped);
    }

    // Click: cut right after the ribbon at `index` (0 = nearest the kite).
    int snip_at(int index) {
        Tail::List dropped;
        if (!tail_.cut_after(tail_.node_at(index), dropped)) return 0;
        return drop_into_decoys(dropped);
    }

    // Index of the tail ribbon nearest (x, y) within kPickRadius, or -1. O(n) walk.
    int ribbon_at(float x, float y) const {
        int best = -1;
        float best_d2 = kPickRadius * kPickRadius;
        for (Tail::Node* p = tail_.list().getHead(); p; p = p->next) {
            const float dx = p->data.x - x;
            const float dy = p->data.y - y;
            if (dx * dx + dy * dy <= best_d2) {
                best_d2 = dx * dx + dy * dy;
                best = p->data.index;
            }
        }
        return best;
    }

    const VectorList<Floating>& decoys() const { return decoys_; }
    int snips() const { return snips_; }

    void set_seed(std::uint32_t seed) { rng_.set_seed(seed); }

    // Put a ribbon in the sky (also used by tests and the F2 demo). Ignored when the pool is full.
    void spawn_ribbon(float x, float y, float vx, float vy, int points) {
        if (floating_.size() >= kMaxFloating) return;
        Floating r;
        r.x = x;
        r.y = y;
        r.vx = vx;
        r.vy = vy;
        r.points = points;
        floating_.push_back(r);
    }

    const VectorList<Floating>& floating() const { return floating_; }

    // The play area, in world units, from (0,0) top-left to (w,h). Bad sizes are ignored.
    void set_arena(float w, float h) {
        if (!std::isfinite(w) || !std::isfinite(h) || !(w > 0.0f) || !(h > 0.0f)) return;
        arena_w_ = w;
        arena_h_ = h;
    }
    bool has_arena() const { return arena_w_ > 0.0f; }
    float arena_w() const { return arena_w_; }
    float arena_h() const { return arena_h_; }

    // Start a new round: place the kite and drop its whole tail (a fresh, light kite).
    // A reset with any NaN or infinite value is ignored and nothing changes.
    void reset(float x, float y, float heading_deg) {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(heading_deg)) return;
        tail_.clear();
        floating_.clear();
        decoys_.clear();
        snips_ = 0;
        gusts_ = Queue<Gust>();
        gust_timer_ = kFirstGustDelay;
        active_left_ = 0.0f;
        gusts_arrived_ = 0;
        spawn_timer_ = 0.0f;
        score_ = 0;
        state_.x = x;
        state_.y = y;
        state_.heading_deg = wrap_deg(heading_deg);
    }

    // A NaN or infinite value is ignored and the previous setting is kept.
    void set_speed(float units_per_second) {
        if (std::isfinite(units_per_second)) speed_ = units_per_second;
    }
    void set_turn_speed_deg(float deg_per_second) {
        if (std::isfinite(deg_per_second)) turn_speed_deg_ = deg_per_second;
    }

    // Advance by dt seconds. steer is clamped to -1 (full left) .. +1 (full right).
    // A zero, negative, NaN or infinite dt changes nothing. A NaN or infinite steer
    // counts as 0. If the result would not be finite (an overflow from huge values),
    // the step is skipped. So the position and heading are always finite.
    void step(float dt, float steer) {
        if (!(dt > 0.0f) || !std::isfinite(dt)) return;
        if (!std::isfinite(steer)) steer = 0.0f;
        if (steer > 1.0f) steer = 1.0f;
        if (steer < -1.0f) steer = -1.0f;

        // Near an edge, the arena steers back toward the middle (no penalty).
        if (has_arena() && in_edge_margin()) steer = steer_toward(arena_w_ * 0.5f, arena_h_ * 0.5f);

        const float heading = wrap_deg(state_.heading_deg + steer * effective_turn_speed_deg() * dt);
        const float rad = heading * kDegToRad;
        float nx = state_.x + std::sin(rad) * speed_ * dt;
        if (active_left_ > 0.0f) nx += active_.dir * active_.strength * dt;  // the gust shoves sideways
        const float ny = state_.y - std::cos(rad) * speed_ * dt;

        // Huge finite settings or dt can overflow to inf or NaN. Then skip the whole
        // step, so the state is always finite.
        if (!std::isfinite(heading) || !std::isfinite(nx) || !std::isfinite(ny)) return;
        state_.heading_deg = heading;
        state_.x = nx;
        state_.y = ny;

        // Hard edge: a heavy tail turns too slowly to escape the margin by steering,
        // so the kite slides along the arena border instead of leaving it.
        if (has_arena()) {
            if (state_.x < 0.0f) state_.x = 0.0f;
            if (state_.x > arena_w_) state_.x = arena_w_;
            if (state_.y < 0.0f) state_.y = 0.0f;
            if (state_.y > arena_h_) state_.y = arena_h_;
        }
        tail_.follow(tail_anchor_x(), tail_anchor_y());
        update_floating(dt);
        update_decoys(dt);
        update_gusts(dt);
        catch_floating();
    }

    bool in_edge_margin() const {
        return state_.x < kArenaMargin || state_.x > arena_w_ - kArenaMargin ||
               state_.y < kArenaMargin || state_.y > arena_h_ - kArenaMargin;
    }

    // The point the tail hangs from: kTailAnchorBack behind the kite, opposite the heading.
    float tail_anchor_x() const { return state_.x - std::sin(state_.heading_deg * kDegToRad) * kTailAnchorBack; }
    float tail_anchor_y() const { return state_.y + std::cos(state_.heading_deg * kDegToRad) * kTailAnchorBack; }

    // Turn speed with the tail's drag applied: a heavier tail turns slower.
    float effective_turn_speed_deg() const { return turn_speed_deg_ * Tail::turn_factor(tail_.length()); }

    // Catch a ribbon: it joins the end of the tail.
    Tail::Node* add_ribbon(int points) { return tail_.append(points, tail_anchor_x(), tail_anchor_y()); }

    Tail& tail() { return tail_; }
    const Tail& tail() const { return tail_; }

    // The steer value (-1..1) that turns toward the point (tx, ty), for mouse steering.
    // It is the signed angle between the heading and the direction to the target,
    // taken the short way round, and reaches full steer at 45 degrees or more off.
    // A target exactly on the kite gives 0.
    float steer_toward(float tx, float ty) const {
        if (!std::isfinite(tx) || !std::isfinite(ty)) return 0.0f;  // a bad target means no steer
        const float dx = tx - state_.x;
        const float dy = ty - state_.y;
        if (dx == 0.0f && dy == 0.0f) return 0.0f;
        const float kRadToDeg = 180.0f / 3.14159265358979323846f;
        const float target_deg = std::atan2(dx, -dy) * kRadToDeg;  // 0 = up, 90 = right
        const float diff = wrap_deg(target_deg - state_.heading_deg + 180.0f) - 180.0f;  // [-180, 180)
        float steer = diff / 45.0f;
        if (steer > 1.0f) steer = 1.0f;
        if (steer < -1.0f) steer = -1.0f;
        return steer;
    }

    // Which steer value to use this frame. A pressed key (key_steer != 0) always wins;
    // otherwise, if the mouse is active, steer toward it; otherwise fly straight.
    // A NaN or infinite key_steer does not count as a pressed key. Keys are exactly
    // -1, 0 or 1, so there is no deadzone; analog input would need one here.
    float steer_for_input(float key_steer, bool mouse_active, float mouse_x, float mouse_y) const {
        if (std::isfinite(key_steer) && key_steer != 0.0f) return key_steer;
        if (mouse_active) return steer_toward(mouse_x, mouse_y);
        return 0.0f;
    }

    const State& state() const { return state_; }
    float speed() const { return speed_; }
    float turn_speed_deg() const { return turn_speed_deg_; }
};
