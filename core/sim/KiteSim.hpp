// core/sim/KiteSim.hpp - the kite's flight: constant speed along a heading that
// turns with the steer input. Pure C++17: no engine includes (rule P2).
//
// Screen convention: x grows to the right, y grows downward. Heading 0 degrees
// points up the screen (negative y), 90 points right (positive x), so a positive
// steer turns clockwise as seen on screen.
#pragma once
#include <cmath>

#include <cstdint>

#include "../dsa/MinHeap.hpp"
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

    // A rival kite. It flies like ours (heading + constant speed) toward the target
    // it picked from a MinHeap of candidates.
    struct Rival {
        float x = 0.0f;
        float y = 0.0f;
        float heading = 180.0f;
        float pause = 0.0f;         // seconds left chewing a decoy or stunned after a hit
        float retarget = 0.0f;      // seconds until it picks a target again
        float cut_cooldown = 0.0f;  // seconds before it can cut a tail again
        int target_kind = 0;        // kTargetKite or kTargetDecoy
        int target_index = -1;      // decoy slot when target_kind == kTargetDecoy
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
        g.strength = rng_.range(kGustMin, kGustMax);
        return g;
    }

    void update_gusts(float dt) {
        if (!has_arena()) return;
        if (active_left_ > 0.0f) active_left_ -= dt;
        while (gusts_.size() < kGustLookahead) gusts_.enqueue(random_gust());
        gust_timer_ -= dt;
        while (gust_timer_ <= 0.0f) {      // a long step can be due for more than one arrival
            active_ = gusts_.front();     // the front of the line arrives...
            gusts_.dequeue();             // ...and leaves the queue (O(1))
            active_left_ = kGustDuration;
            gusts_arrived_++;
            gust_timer_ += rng_.range(kGustGapMin, kGustGapMax);
            gusts_.enqueue(random_gust()); // a new one joins at the back
        }
    }

    // Rivals and hearts.
    bool rivals_enabled_ = false;    // the game turns them on; most tests leave them off
    VectorList<Rival> rivals_;
    float elapsed_ = 0.0f;           // seconds since reset (drives the rival schedule)
    int hearts_ = kHearts;
    float invuln_ = 0.0f;            // seconds of safety left after a hit
    bool game_over_ = false;
    int heap_picks_ = 0;             // MinHeap builds + pops so far (F3 overlay)

    // A candidate target in a rival's MinHeap: cheaper is better.
    struct Target {
        float cost;
        int kind;
        int index;
        bool operator<(const Target& o) const { return cost < o.cost; }
    };

    static float dist(float ax, float ay, float bx, float by) {
        return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }

    bool decoy_claimed(int decoy, int except) const {
        for (int j = 0; j < rivals_.size(); j++) {
            const Rival& o = rivals_.get(j);
            if (j != except && o.target_kind == kTargetDecoy && o.target_index == decoy) return true;
        }
        return false;
    }

    // Build a MinHeap of every target (the kite, every decoy) with
    // cost = distance / value (a decoy is worth kDecoyValue, the kite 1), then pop
    // the cheapest. If another rival already chases that decoy, pop the next one,
    // so rivals spread out. The kite is never "claimed", so the loop always ends.
    void choose_target(int r) {
        Rival& rv = rivals_.get(r);
        MinHeap<Target> heap;
        heap.insert(Target{dist(rv.x, rv.y, state_.x, state_.y), kTargetKite, -1});
        for (int i = 0; i < decoys_.size(); i++) {
            const Floating& d = decoys_.get(i);
            heap.insert(Target{dist(rv.x, rv.y, d.x, d.y) / kDecoyValue, kTargetDecoy, i});
        }
        Target t{0.0f, kTargetKite, -1};
        while (heap.extractMin(t)) {
            if (t.kind == kTargetKite || !decoy_claimed(t.index, r)) break;
        }
        rv.target_kind = t.kind;
        rv.target_index = t.index;
        heap_picks_++;
    }

    void retarget_all() {
        for (int j = 0; j < rivals_.size(); j++) rivals_.get(j).retarget = 0.0f;
    }

    // Index of the NEAREST tail ribbon within kTailHitRadius of (x, y), or -1.
    // (Neighbours are 28 px apart, so more than one can be in range.)
    int tail_ribbon_near(float x, float y) const {
        int best = -1;
        float best_d = kTailHitRadius;
        for (Tail::Node* p = tail_.list().getHead(); p; p = p->next) {
            const float d = dist(p->data.x, p->data.y, x, y);
            if (d < best_d) {
                best_d = d;
                best = p->data.index;
            }
        }
        return best;
    }

    void update_rivals(float dt) {
        if (!rivals_enabled_ || !has_arena()) return;
        elapsed_ += dt;
        while (rivals_.size() < rivals_wanted(elapsed_)) {
            spawn_rival(rng_.range(200.0f, arena_w_ - 200.0f), -60.0f, 180.0f);
        }
        if (invuln_ > 0.0f) invuln_ -= dt;

        // Move every rival toward its target.
        for (int r = 0; r < rivals_.size(); r++) {
            Rival& rv = rivals_.get(r);
            if (rv.cut_cooldown > 0.0f) rv.cut_cooldown -= dt;
            if (rv.pause > 0.0f) {
                rv.pause -= dt;
                continue;
            }
            rv.retarget -= dt;
            const bool lost = rv.target_kind == kTargetDecoy && rv.target_index >= decoys_.size();
            if (rv.retarget <= 0.0f || lost) {
                choose_target(r);
                rv.retarget = kRetargetEvery;
            }
            float tx = state_.x, ty = state_.y;
            if (rv.target_kind == kTargetDecoy) {
                tx = decoys_.get(rv.target_index).x;
                ty = decoys_.get(rv.target_index).y;
            }
            const float steer = steer_from(rv.x, rv.y, rv.heading, tx, ty);
            rv.heading = wrap_deg(rv.heading + steer * kRivalTurnDeg * dt);
            rv.x += std::sin(rv.heading * kDegToRad) * kRivalSpeed * dt;
            rv.y -= std::cos(rv.heading * kDegToRad) * kRivalSpeed * dt;
        }

        // Collisions: eat a decoy, else hit the kite, else cut the tail.
        for (int r = 0; r < rivals_.size(); r++) {
            Rival& rv = rivals_.get(r);
            if (rv.pause > 0.0f) continue;
            bool ate = false;
            for (int j = decoys_.size() - 1; j >= 0; j--) {
                if (dist(rv.x, rv.y, decoys_.get(j).x, decoys_.get(j).y) < kEatRadius) {
                    decoys_.removeSwap(j);   // slots moved, so everyone re-picks a target
                    rv.pause = kEatPause;
                    retarget_all();
                    ate = true;
                    break;
                }
            }
            if (ate) continue;
            if (invuln_ <= 0.0f && dist(rv.x, rv.y, state_.x, state_.y) < kRivalHitRadius) {
                hearts_--;
                invuln_ = kInvulnTime;
                rv.pause = kStunPause;
                if (hearts_ <= 0) {
                    hearts_ = 0;
                    game_over_ = true;
                    return;  // frozen now: no more eating or cutting this step
                }
                continue;
            }
            if (rv.cut_cooldown <= 0.0f) {
                const int idx = tail_ribbon_near(rv.x, rv.y);
                if (idx >= 0 && snip_at(idx) > 0) {   // a forced snip: cut after the touched ribbon
                    rv.cut_cooldown = kCutCooldown;
                    retarget_all();                   // fresh bait just dropped
                }
            }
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
            if (has_arena() && d.y > arena_h_ + kDespawnPad) {
                decoys_.removeSwap(i);
                retarget_all();  // slots moved: a rival's target index may now point at another decoy
            }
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

    // Steer (-1..1) for something at (x, y) facing `heading` to turn toward (tx, ty):
    // the signed angle the short way round, full steer at 45 degrees or more.
    static float steer_from(float x, float y, float heading, float tx, float ty) {
        if (!std::isfinite(tx) || !std::isfinite(ty)) return 0.0f;
        const float dx = tx - x;
        const float dy = ty - y;
        if (dx == 0.0f && dy == 0.0f) return 0.0f;
        const float kRadToDeg = 180.0f / 3.14159265358979323846f;
        const float target_deg = std::atan2(dx, -dy) * kRadToDeg;  // 0 = up, 90 = right
        const float diff = wrap_deg(target_deg - heading + 180.0f) - 180.0f;  // [-180, 180)
        float steer = diff / 45.0f;
        if (steer > 1.0f) steer = 1.0f;
        if (steer < -1.0f) steer = -1.0f;
        return steer;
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
    // The refill loop enqueues until there are kGustLookahead (+1 right after an
    // arrival); it must stay below the queue's fixed size or enqueue would fail forever.
    static_assert(kGustLookahead + 1 < Queue<Gust>::MAX, "gust lookahead must fit in the Queue");
    static constexpr float kGustDuration = 1.5f;        // how long one gust blows
    static constexpr float kFirstGustDelay = 4.0f;      // calm start
    static constexpr float kGustGapMin = 3.5f;          // seconds between arrivals
    static constexpr float kGustGapMax = 6.5f;
    static constexpr float kGustMin = 120.0f;           // gust strength band, px/s
    static constexpr float kGustMax = 220.0f;

    // HUD strength tier for a gust: the band split into thirds -> 1, 2 or 3 chevrons.
    static int gust_tier(float strength) {
        const float third = (kGustMax - kGustMin) / 3.0f;
        if (strength < kGustMin + third) return 1;
        if (strength < kGustMin + 2.0f * third) return 2;
        return 3;
    }

    const Queue<Gust>& gusts() const { return gusts_; }
    float time_to_next_gust() const { return gust_timer_; }
    bool gust_active() const { return active_left_ > 0.0f; }
    const Gust& active_gust() const { return active_; }
    int gusts_arrived() const { return gusts_arrived_; }

    static constexpr int kTargetKite = 0;
    static constexpr int kTargetDecoy = 1;
    static constexpr int kMaxRivals = 3;
    static constexpr float kRivalFirstAt = 3.0f;        // seconds of calm before the first rival
    static constexpr float kRivalSecondAt = 45.0f;
    static constexpr float kRivalThirdAt = 90.0f;
    static constexpr float kRivalSpeed = 230.0f;
    static constexpr float kRivalTurnDeg = 150.0f;
    static constexpr float kRetargetEvery = 0.25f;      // seconds between heap picks
    static constexpr float kDecoyValue = 3.0f;          // a decoy looks 3x closer than the kite
    static constexpr int kHearts = 3;
    static constexpr float kInvulnTime = 1.5f;          // safe time after losing a heart
    static constexpr float kRivalHitRadius = 64.0f;     // rival touches the kite (both drawn ~67 px to the tip)
    static constexpr float kEatRadius = 44.0f;          // rival grabs a decoy
    static constexpr float kEatPause = 2.0f;
    static constexpr float kStunPause = 1.0f;           // a rival that hit the kite backs off
    static constexpr float kTailHitRadius = 34.0f;      // rival touches a tail ribbon
    static constexpr float kCutCooldown = 0.6f;

    // How many rivals should be in the sky `elapsed` seconds into a round.
    static int rivals_wanted(float elapsed) {
        if (elapsed >= kRivalThirdAt) return 3;
        if (elapsed >= kRivalSecondAt) return 2;
        if (elapsed >= kRivalFirstAt) return 1;
        return 0;
    }

    void set_rivals_enabled(bool on) { rivals_enabled_ = on; }

    // Put a rival in the sky (also used by tests and the F2 demo). Ignored when 3 are up.
    void spawn_rival(float x, float y, float heading_deg) {
        if (rivals_.size() >= kMaxRivals) return;
        Rival rv;
        rv.x = x;
        rv.y = y;
        rv.heading = wrap_deg(heading_deg);
        rivals_.push_back(rv);
    }

    static constexpr int kDemoRibbons = 14;

    // F2: the class demo's starting state, the same every time it is pressed:
    // a 14-ribbon tail (sluggish kite), two rivals diving in from the top corners,
    // full hearts, an empty sky, score 0. Press Space to escape.
    void demo_setup() {
        tail_.clear();
        for (int i = 0; i < kDemoRibbons; i++) add_ribbon(1 + i % 3);
        decoys_.clear();
        floating_.clear();
        spawn_timer_ = 0.0f;
        score_ = 0;
        snips_ = 0;
        elapsed_ = kRivalSecondAt;  // the schedule wants exactly 2 rivals now
        clear_rivals();
        const float w = has_arena() ? arena_w_ : 1920.0f;
        spawn_rival(200.0f, -40.0f, 135.0f);
        spawn_rival(w - 200.0f, -40.0f, 225.0f);
        hearts_ = kHearts;
        invuln_ = 0.0f;
        game_over_ = false;
    }

    // F3: heap blocks the sim should own right now: one node per tail ribbon plus
    // one array per pool that has allocated. Equal to dsa::live_allocations()
    // (when this is the only sim alive) means nothing leaked.
    int expected_live_blocks() const {
        return tail_.length() + (floating_.capacity() > 0 ? 1 : 0) +
               (decoys_.capacity() > 0 ? 1 : 0) + (rivals_.capacity() > 0 ? 1 : 0);
    }
    int heap_picks() const { return heap_picks_; }

    void clear_rivals() { rivals_.clear(); }  // used by the F2 demo and tests

    const VectorList<Rival>& rivals() const { return rivals_; }
    int hearts() const { return hearts_; }
    bool invulnerable() const { return invuln_ > 0.0f; }
    bool game_over() const { return game_over_; }

    static constexpr float kDecoyGravity = 220.0f;      // decoys fall faster and faster
    static constexpr int kMaxDecoys = 32;               // pool cap (no arena means they never fall out)
    static constexpr float kPickRadius = 30.0f;         // how close a click must be to a tail ribbon

    // Space: cut after the middle ribbon. Returns how many ribbons dropped (0 = nothing cut).
    int snip() {
        if (game_over_) return 0;  // the round is frozen
        Tail::List dropped;
        if (!tail_.cut_middle(dropped)) return 0;
        return drop_into_decoys(dropped);
    }

    // Click: cut right after the ribbon at `index` (0 = nearest the kite).
    int snip_at(int index) {
        if (game_over_) return 0;  // the round is frozen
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
        active_ = Gust();
        active_left_ = 0.0f;
        gusts_arrived_ = 0;
        rivals_.clear();
        elapsed_ = 0.0f;
        hearts_ = kHearts;
        invuln_ = 0.0f;
        game_over_ = false;
        heap_picks_ = 0;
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
        if (game_over_) return;  // out of hearts: the round is frozen until reset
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
        update_rivals(dt);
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
        return steer_from(state_.x, state_.y, state_.heading_deg, tx, ty);  // a bad target gives 0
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
