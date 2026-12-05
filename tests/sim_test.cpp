// tests/sim_test.cpp - tests for core/sim/KiteSim.hpp and core/sim/Tail.hpp
// Build: g++ -std=c++17 -Wall -Wextra -Werror tests/sim_test.cpp -o sim_test && ./sim_test
#include <cmath>
#include <cstdio>
#include <limits>

#include "../core/dsa/Live.hpp"
#include "../core/sim/KiteSim.hpp"
#include "../core/sim/Rng.hpp"

static int g_checks = 0;
static int g_fails = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) { ++g_fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static bool near(float a, float b, float eps = 0.001f) { return std::fabs(a - b) <= eps; }

static KiteSim make_sim(float speed, float turn_deg) {
    KiteSim s;
    s.reset(0.0f, 0.0f, 0.0f);
    s.set_speed(speed);
    s.set_turn_speed_deg(turn_deg);
    return s;
}

static void test_flight() {
    // heading 0 flies up the screen (negative y)
    KiteSim s = make_sim(100.0f, 90.0f);
    s.step(1.0f, 0.0f);
    CHECK(near(s.state().x, 0.0f) && near(s.state().y, -100.0f));
    CHECK(near(s.state().heading_deg, 0.0f));

    // heading 90 flies right (positive x)
    KiteSim r;
    r.reset(10.0f, 20.0f, 90.0f);
    r.set_speed(50.0f);
    r.step(2.0f, 0.0f);
    CHECK(near(r.state().x, 110.0f) && near(r.state().y, 20.0f));
}

static void test_steering() {
    // steer +1 turns clockwise at turn_speed_deg per second
    KiteSim s = make_sim(0.0f, 90.0f);
    s.step(0.5f, 1.0f);
    CHECK(near(s.state().heading_deg, 45.0f));

    // steer is clamped to -1..1
    KiteSim c = make_sim(0.0f, 90.0f);
    c.step(0.5f, 5.0f);
    CHECK(near(c.state().heading_deg, 45.0f));

    // half steer turns half as fast
    KiteSim h = make_sim(0.0f, 90.0f);
    h.step(1.0f, 0.5f);
    CHECK(near(h.state().heading_deg, 45.0f));

    // negative steer turns left and the heading wraps into [0, 360)
    KiteSim l = make_sim(0.0f, 90.0f);
    l.step(1.0f, -1.0f);
    CHECK(near(l.state().heading_deg, 270.0f));
    l.step(4.0f, 1.0f);              // +360 degrees: back to 270
    CHECK(near(l.state().heading_deg, 270.0f));
    CHECK(l.state().heading_deg >= 0.0f && l.state().heading_deg < 360.0f);

    // a heavier (slower) turn rate turns less in the same time
    KiteSim fast = make_sim(0.0f, 220.0f);
    KiteSim slow = make_sim(0.0f, 95.0f);
    fast.step(0.25f, 1.0f);
    slow.step(0.25f, 1.0f);
    CHECK(fast.state().heading_deg > slow.state().heading_deg);
}

static void test_steer_toward() {
    KiteSim s = make_sim(0.0f, 90.0f);          // at (0,0), heading 0 (up)
    CHECK(near(s.steer_toward(0.0f, -100.0f), 0.0f));    // straight ahead
    CHECK(near(s.steer_toward(100.0f, 0.0f), 1.0f));     // 90 degrees right: full right
    CHECK(near(s.steer_toward(-100.0f, 0.0f), -1.0f));   // 90 degrees left: full left
    CHECK(s.steer_toward(10.0f, -100.0f) > 0.0f && s.steer_toward(10.0f, -100.0f) < 0.2f);  // ~5.7 deg off: gentle right
    CHECK(near(s.steer_toward(0.0f, 0.0f), 0.0f));       // target on the kite: no steer
    CHECK(near(s.steer_toward(0.0f, 100.0f), -1.0f));    // dead behind: picks left, still full

    // the turn is taken the short way across 0/360
    KiteSim w;
    w.reset(0.0f, 0.0f, 350.0f);
    CHECK(near(w.steer_toward(0.0f, -100.0f), 10.0f / 45.0f));   // 10 degrees to the right
    KiteSim v;
    v.reset(0.0f, 0.0f, 10.0f);
    CHECK(near(v.steer_toward(0.0f, -100.0f), -10.0f / 45.0f));  // 10 degrees to the left

    // the direction is measured from the kite, not from the origin
    KiteSim o;
    o.reset(100.0f, 50.0f, 0.0f);
    CHECK(near(o.steer_toward(100.0f, -50.0f), 0.0f));           // straight up from (100,50)
    const float gentle = std::atan(10.0f / 100.0f) * 180.0f / 3.14159265f / 45.0f;
    CHECK(near(o.steer_toward(110.0f, -50.0f), gentle));         // 10 right, 100 up
    CHECK(near(o.steer_toward(0.0f, 50.0f), -1.0f));             // due left of the kite

    // and after the kite has flown away from where it started
    KiteSim f = make_sim(100.0f, 90.0f);
    f.step(1.0f, 0.0f);                                          // now at (0, -100), heading 0
    CHECK(near(f.state().y, -100.0f));
    CHECK(near(f.steer_toward(10.0f, -200.0f), gentle));         // 10 right, 100 up from (0,-100)
}

static void test_steer_for_input() {
    KiteSim s = make_sim(0.0f, 90.0f);   // at (0,0), heading 0

    // a pressed key wins over the mouse, even when the mouse points the other way
    CHECK(near(s.steer_for_input(-1.0f, true, 500.0f, 0.0f), -1.0f));
    CHECK(near(s.steer_for_input(0.25f, true, -500.0f, 0.0f), 0.25f));

    // no key and an active mouse: steer toward the mouse
    CHECK(near(s.steer_for_input(0.0f, true, 500.0f, 0.0f), 1.0f));
    CHECK(near(s.steer_for_input(0.0f, true, -500.0f, 0.0f), -1.0f));
    CHECK(near(s.steer_for_input(0.0f, true, 0.0f, -500.0f), 0.0f));

    // no key and no mouse: fly straight
    CHECK(near(s.steer_for_input(0.0f, false, 500.0f, 0.0f), 0.0f));

    // the chosen value drives step() the same way as passing it directly
    KiteSim a = make_sim(0.0f, 90.0f);
    KiteSim b = make_sim(0.0f, 90.0f);
    a.step(0.5f, a.steer_for_input(0.0f, true, 500.0f, 0.0f));
    b.step(0.5f, 1.0f);
    CHECK(near(a.state().heading_deg, b.state().heading_deg));
}

static void test_reset_wraps_heading() {
    KiteSim s;
    s.reset(0.0f, 0.0f, -90.0f);
    CHECK(near(s.state().heading_deg, 270.0f));
    s.reset(0.0f, 0.0f, 720.0f);
    CHECK(near(s.state().heading_deg, 0.0f));
    s.reset(0.0f, 0.0f, 450.0f);
    CHECK(near(s.state().heading_deg, 90.0f));
    s.reset(0.0f, 0.0f, 360.0f);
    CHECK(near(s.state().heading_deg, 0.0f));
    s.reset(0.0f, 0.0f, -720.0f);
    CHECK(near(s.state().heading_deg, 0.0f));

    // a tiny negative angle rounds up to exactly 360 in float; it must come out as 0, never 360
    s.reset(0.0f, 0.0f, -1e-6f);
    CHECK(s.state().heading_deg >= 0.0f && s.state().heading_deg < 360.0f);
    CHECK(near(s.state().heading_deg, 0.0f));
    s.reset(0.0f, 0.0f, 0.0f);
    s.step(1.0f, -1e-9f);                    // steers a hair left from heading 0
    CHECK(s.state().heading_deg >= 0.0f && s.state().heading_deg < 360.0f);
}

static void test_reset_and_determinism() {
    KiteSim a = make_sim(120.0f, 200.0f);
    KiteSim b = make_sim(120.0f, 200.0f);
    for (int i = 0; i < 600; ++i) {
        float steer = (i % 90 < 30) ? 1.0f : ((i % 90 < 60) ? -0.5f : 0.0f);
        a.step(1.0f / 60.0f, steer);
        b.step(1.0f / 60.0f, steer);
    }
    CHECK(a.state().x == b.state().x && a.state().y == b.state().y);
    CHECK(a.state().heading_deg == b.state().heading_deg);

    a.reset(5.0f, 6.0f, 30.0f);
    CHECK(near(a.state().x, 5.0f) && near(a.state().y, 6.0f) && near(a.state().heading_deg, 30.0f));

    // zero or negative dt changes nothing
    KiteSim z = make_sim(100.0f, 90.0f);
    z.step(0.0f, 1.0f);
    z.step(-1.0f, 1.0f);
    CHECK(near(z.state().x, 0.0f) && near(z.state().y, 0.0f) && near(z.state().heading_deg, 0.0f));
}

static bool finite_state(const KiteSim& s) {
    return std::isfinite(s.state().x) && std::isfinite(s.state().y) && std::isfinite(s.state().heading_deg);
}

static void test_non_finite_input() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    // a NaN or infinite dt changes nothing
    KiteSim a = make_sim(100.0f, 90.0f);
    a.step(nan, 1.0f);
    a.step(inf, 0.0f);
    CHECK(finite_state(a));
    CHECK(near(a.state().x, 0.0f) && near(a.state().y, 0.0f) && near(a.state().heading_deg, 0.0f));

    // a NaN or infinite steer is treated as 0 (fly straight) and never poisons the state
    KiteSim b = make_sim(100.0f, 90.0f);
    b.step(1.0f, nan);
    CHECK(finite_state(b));
    CHECK(near(b.state().heading_deg, 0.0f) && near(b.state().y, -100.0f));
    b.step(1.0f, inf);
    CHECK(finite_state(b));
    CHECK(near(b.state().heading_deg, 0.0f) && near(b.state().y, -200.0f));

    // the kite still steers normally afterwards
    b.step(0.5f, 1.0f);
    CHECK(near(b.state().heading_deg, 45.0f));

    // non-finite settings are ignored, so the previous value stays
    KiteSim c = make_sim(100.0f, 90.0f);
    c.set_speed(nan);
    c.set_speed(inf);
    c.set_speed(-inf);
    CHECK(near(c.speed(), 100.0f));
    c.set_turn_speed_deg(nan);
    c.set_turn_speed_deg(inf);
    CHECK(near(c.turn_speed_deg(), 90.0f));
    c.step(1.0f, 1.0f);
    CHECK(finite_state(c));
    CHECK(near(c.state().heading_deg, 90.0f));

    // a reset with any non-finite value is ignored and leaves the state alone
    KiteSim d = make_sim(100.0f, 90.0f);
    d.step(1.0f, 0.0f);                       // now at (0, -100)
    d.reset(nan, 5.0f, 10.0f);
    d.reset(5.0f, inf, 10.0f);
    d.reset(5.0f, 5.0f, nan);
    CHECK(finite_state(d));
    CHECK(near(d.state().x, 0.0f) && near(d.state().y, -100.0f) && near(d.state().heading_deg, 0.0f));
    d.reset(7.0f, 8.0f, 30.0f);               // a good reset still works afterwards
    CHECK(near(d.state().x, 7.0f) && near(d.state().y, 8.0f) && near(d.state().heading_deg, 30.0f));

    // huge finite settings or dt that would overflow to inf: the step is skipped, state stays finite and unchanged
    KiteSim h = make_sim(100.0f, 90.0f);
    h.set_speed(3.0e38f);
    h.step(2.0f, 0.0f);                       // y would overflow to -inf
    CHECK(finite_state(h));
    CHECK(near(h.state().x, 0.0f) && near(h.state().y, 0.0f) && near(h.state().heading_deg, 0.0f));
    h.set_speed(100.0f);
    h.set_turn_speed_deg(3.0e38f);
    h.step(2.0f, 1.0f);                       // heading would overflow to inf
    CHECK(finite_state(h));
    CHECK(near(h.state().x, 0.0f) && near(h.state().y, 0.0f) && near(h.state().heading_deg, 0.0f));
    h.set_turn_speed_deg(90.0f);
    h.step(1.0e37f, 0.0f);                    // a huge but finite dt
    CHECK(finite_state(h));
    CHECK(near(h.state().x, 0.0f) && near(h.state().y, 0.0f));
    h.step(1.0f, 0.0f);                       // and the kite flies normally afterwards
    CHECK(near(h.state().y, -100.0f));

    // a non-finite mouse position gives 0, inside the documented -1..1 range
    KiteSim m = make_sim(0.0f, 90.0f);
    CHECK(m.steer_toward(nan, 0.0f) == 0.0f);
    CHECK(m.steer_toward(0.0f, inf) == 0.0f);
    CHECK(m.steer_for_input(0.0f, true, nan, 0.0f) == 0.0f);
    CHECK(near(m.steer_toward(500.0f, 0.0f), 1.0f));          // finite targets still work

    // a NaN key value is not a pressed key: the mouse (or straight flight) decides
    KiteSim e = make_sim(0.0f, 90.0f);
    CHECK(near(e.steer_for_input(nan, true, 500.0f, 0.0f), 1.0f));
    CHECK(near(e.steer_for_input(nan, false, 500.0f, 0.0f), 0.0f));
    CHECK(near(e.steer_for_input(inf, true, 500.0f, 0.0f), 1.0f));
}

// ---------------------------------------------------------------- Tail (M3 task 3.1)

static float dist(float ax, float ay, float bx, float by) {
    return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

static void test_tail_basics() {
    const int base = dsa::live_allocations();
    {
        Tail t;
        CHECK(t.length() == 0);
        t.append(1, 10.0f, 20.0f);
        t.append(2, 10.0f, 20.0f);
        t.append(3, 10.0f, 20.0f);
        CHECK(t.length() == 3);
        int i = 0;
        for (Tail::Node* n = t.list().getHead(); n; n = n->next, ++i) {
            CHECK(n->data.index == i);                      // index = position from the kite
            CHECK(n->data.points == static_cast<int>(i) + 1);
            CHECK(near(n->data.x, 10.0f) && near(n->data.y, 20.0f));
        }
        CHECK(dsa::live_allocations() == base + 3);           // one node per ribbon
    }
    CHECK(dsa::live_allocations() == base);
}

static void test_turn_factor() {
    CHECK(near(Tail::turn_factor(0), 1.0f));
    CHECK(near(Tail::turn_factor(5), 0.7625f));
    CHECK(near(Tail::turn_factor(12), 0.43f));                // 220 deg/s -> ~95 deg/s
    CHECK(near(Tail::turn_factor(40), 0.43f));                // never below the floor
    for (int n = 0; n < 30; ++n) CHECK(Tail::turn_factor(n + 1) <= Tail::turn_factor(n));
}

static void test_tail_follows_kite() {
    KiteSim s = make_sim(100.0f, 90.0f);                      // flies straight up
    for (int i = 0; i < 5; ++i) s.add_ribbon(1);
    for (int i = 0; i < 180; ++i) s.step(1.0f / 60.0f, 0.0f);  // 3 s
    const Tail& t = s.tail();
    CHECK(t.length() == 5);
    float px = s.tail_anchor_x(), py = s.tail_anchor_y();
    for (Tail::Node* n = t.list().getHead(); n; n = n->next) {
        CHECK(near(dist(n->data.x, n->data.y, px, py), t.spacing(), 0.01f));  // taut rope
        CHECK(n->data.y > py);                               // hangs below (behind) the one ahead
        CHECK(near(n->data.x, 0.0f, 0.01f));
        px = n->data.x;
        py = n->data.y;
    }
}

static void test_tail_slows_turning() {
    KiteSim light = make_sim(0.0f, 220.0f);
    KiteSim heavy = make_sim(0.0f, 220.0f);
    for (int i = 0; i < 12; ++i) heavy.add_ribbon(1);
    CHECK(near(light.effective_turn_speed_deg(), 220.0f));
    CHECK(near(heavy.effective_turn_speed_deg(), 220.0f * 0.43f));
    light.step(0.25f, 1.0f);
    heavy.step(0.25f, 1.0f);
    CHECK(near(light.state().heading_deg, 55.0f));
    CHECK(near(heavy.state().heading_deg, 55.0f * 0.43f));
}

static void test_tail_cut() {
    const int base = dsa::live_allocations();
    {
        Tail t;
        for (int i = 0; i < 6; ++i) t.append(1, 0.0f, 0.0f);
        Tail::Node* cut = t.node_at(2);
        CHECK(cut != nullptr && cut->data.index == 2);
        Tail::List dropped;
        CHECK(t.cut_after(cut, dropped));                     // O(1): uses the stored index
        CHECK(t.length() == 3 && dropped.size() == 3);
        CHECK(t.list().getTail() == cut);
        CHECK(dropped.getHead()->data.index == 3);
        CHECK(dsa::live_allocations() == base + 6);          // nothing freed or copied by the cut

        Tail::Node* added = t.append(2, 0.0f, 0.0f);          // new ribbons continue the numbering
        CHECK(added->data.index == 3 && t.length() == 4);

        Tail::List none;
        CHECK(!t.cut_after(t.list().getTail(), none) && none.empty());   // cutting at the last ribbon drops nothing
        CHECK(!t.cut_after(nullptr, none) && none.empty());
        CHECK(t.node_at(99) == nullptr);
        CHECK(t.length() == 4);
    }
    CHECK(dsa::live_allocations() == base);
}

static void test_tail_cut_middle() {
    const int lengths[] = {0, 1, 2, 5, 6, 14};
    const int kept[] = {0, 1, 1, 3, 3, 7};
    for (int k = 0; k < 6; ++k) {
        Tail t;
        for (int i = 0; i < lengths[k]; ++i) t.append(1, 0.0f, 0.0f);
        Tail::List dropped;
        t.cut_middle(dropped);                                // what Space does
        CHECK(t.length() == kept[k]);
        CHECK(dropped.size() == lengths[k] - kept[k]);
    }
}

static void test_reset_clears_tail() {
    const int base = dsa::live_allocations();
    KiteSim s = make_sim(100.0f, 220.0f);
    for (int i = 0; i < 12; ++i) s.add_ribbon(2);
    CHECK(s.tail().length() == 12 && dsa::live_allocations() == base + 12);
    s.reset(50.0f, 60.0f, 0.0f);                              // a new round: fresh, light kite
    CHECK(s.tail().length() == 0);
    CHECK(near(s.effective_turn_speed_deg(), 220.0f));
    CHECK(dsa::live_allocations() == base);                  // the old ribbons were freed
    Tail::Node* first = s.add_ribbon(1);                     // numbering starts again at 0
    CHECK(first->data.index == 0);

    // a rejected (non-finite) reset changes nothing, the tail included
    s.reset(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f);
    CHECK(s.tail().length() == 1);
}

static void test_tail_ignores_bad_anchor() {
    // An infinite anchor is the dangerous case: the rope is "too long", and without the
    // guard the ribbon would be pulled to inf/NaN. (A NaN anchor never moves anything.)
    Tail t;
    t.append(1, 5.0f, 5.0f);
    t.follow(std::numeric_limits<float>::infinity(), 0.0f);
    CHECK(std::isfinite(t.list().getHead()->data.x) && std::isfinite(t.list().getHead()->data.y));
    CHECK(near(t.list().getHead()->data.x, 5.0f) && near(t.list().getHead()->data.y, 5.0f));
    t.follow(std::numeric_limits<float>::quiet_NaN(), 0.0f);
    CHECK(near(t.list().getHead()->data.x, 5.0f) && near(t.list().getHead()->data.y, 5.0f));
}

// ---------------------------------------------------------------- Rng (M3 task 3.2)

static void test_rng() {
    Rng a(42), b(42), c(43);
    bool all_same = true, any_diff = false;
    for (int i = 0; i < 100; ++i) {
        const std::uint32_t x = a.next(), y = b.next(), z = c.next();
        all_same = all_same && (x == y);
        any_diff = any_diff || (x != z);
    }
    CHECK(all_same);                                         // same seed, same sequence
    CHECK(any_diff);                                         // different seed, different sequence

    Rng z0(0);                                               // seed 0 must not get stuck at 0
    CHECK(z0.next() != 0 && z0.next() != 0);

    Rng r(7);
    bool in_range = true, saw_low = false, saw_high = false;
    for (int i = 0; i < 2000; ++i) {
        const float u = r.unit();
        const float v = r.range(10.0f, 20.0f);
        in_range = in_range && u >= 0.0f && u < 1.0f && v >= 10.0f && v < 20.0f;
        saw_low = saw_low || v < 11.0f;
        saw_high = saw_high || v > 19.0f;
    }
    CHECK(in_range && saw_low && saw_high);                  // covers the whole range

    Rng p(9);
    int hits = 0;
    for (int i = 0; i < 10000; ++i) hits += p.chance(0.3f) ? 1 : 0;
    CHECK(hits > 2700 && hits < 3300);                       // about 30 %
}

// ---------------------------------------------------------------- Arena (M3 task 3.2)

static void test_arena_steers_back() {
    // flying out of the left edge, no input: the arena turns the kite back inside
    KiteSim s = make_sim(200.0f, 220.0f);
    s.set_arena(1000.0f, 800.0f);
    s.reset(30.0f, 400.0f, 270.0f);                          // already in the left margin, heading left
    for (int i = 0; i < 180; ++i) s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.state().x > KiteSim::kArenaMargin);
    CHECK(s.state().y > 0.0f && s.state().y < 800.0f);

    // long free flight with no input never leaves the arena by more than the margin
    KiteSim f = make_sim(260.0f, 220.0f);
    f.set_arena(1000.0f, 800.0f);
    f.reset(500.0f, 400.0f, 10.0f);
    bool inside = true;
    for (int i = 0; i < 1800; ++i) {
        f.step(1.0f / 60.0f, 0.0f);
        const auto& st = f.state();
        inside = inside && st.x > -KiteSim::kArenaMargin && st.x < 1000.0f + KiteSim::kArenaMargin &&
                 st.y > -KiteSim::kArenaMargin && st.y < 800.0f + KiteSim::kArenaMargin;
    }
    CHECK(inside);

    // inside the safe area the player's steer is untouched
    KiteSim c = make_sim(0.0f, 90.0f);
    c.set_arena(1000.0f, 800.0f);
    c.reset(500.0f, 400.0f, 0.0f);
    c.step(0.5f, 1.0f);
    CHECK(near(c.state().heading_deg, 45.0f));

    // bad sizes are ignored (free flight stays free)
    KiteSim n = make_sim(100.0f, 90.0f);
    n.set_arena(-5.0f, 100.0f);
    n.set_arena(std::numeric_limits<float>::infinity(), 100.0f);
    n.step(1.0f, 0.0f);
    CHECK(near(n.state().y, -100.0f));                       // flew straight out of "nowhere"
}

// ---------------------------------------------------------------- Floating ribbons (M3 task 3.2)

static KiteSim make_arena_sim(std::uint32_t seed) {
    KiteSim s = make_sim(0.0f, 220.0f);                      // kite parked mid-arena
    s.set_arena(1920.0f, 1080.0f);
    s.reset(960.0f, 540.0f, 0.0f);
    s.set_seed(seed);
    return s;
}

static void run(KiteSim& s, float seconds) {
    const int frames = static_cast<int>(seconds * 60.0f + 0.5f);
    for (int i = 0; i < frames; ++i) s.step(1.0f / 60.0f, 0.0f);
}

static void test_floating_spawn() {
    KiteSim none = make_sim(0.0f, 90.0f);                    // no arena: nothing spawns
    run(none, 5.0f);
    CHECK(none.floating().size() == 0);

    KiteSim s = make_arena_sim(1);
    run(s, 1.0f);
    CHECK(s.floating().size() == 1);                         // one every 0.8 s
    run(s, 19.0f);
    CHECK(s.floating().size() > 0 && s.floating().size() <= KiteSim::kMaxFloating);
    bool ok = true;
    for (int i = 0; i < s.floating().size(); ++i) {
        const auto& r = s.floating().get(i);
        ok = ok && r.x >= -KiteSim::kDespawnPad && r.x <= 1920.0f + KiteSim::kDespawnPad;
        ok = ok && r.y >= -KiteSim::kDespawnPad && r.y <= 1080.0f + KiteSim::kDespawnPad;
        ok = ok && r.points >= 1 && r.points <= 3;
    }
    CHECK(ok);

    // same seed, same sky; different seed, different sky
    KiteSim a = make_arena_sim(5), b = make_arena_sim(5), c = make_arena_sim(6);
    run(a, 5.0f); run(b, 5.0f); run(c, 5.0f);
    bool same = a.floating().size() == b.floating().size();
    for (int i = 0; same && i < a.floating().size(); ++i)
        same = a.floating().get(i).x == b.floating().get(i).x && a.floating().get(i).y == b.floating().get(i).y;
    CHECK(same);
    CHECK(c.floating().size() > 0 && a.floating().get(0).y != c.floating().get(0).y);
}

static void test_floating_despawn_and_reset() {
    KiteSim s = make_arena_sim(3);
    s.spawn_ribbon(1920.0f + KiteSim::kDespawnPad - 5.0f, 500.0f, 100.0f, 0.0f, 1);  // about to leave
    CHECK(s.floating().size() == 1);
    run(s, 0.2f);
    CHECK(s.floating().size() == 0);                         // drifted out and was removed

    for (int i = 0; i < KiteSim::kMaxFloating + 5; ++i) s.spawn_ribbon(100.0f, 100.0f, 0.0f, 0.0f, 2);
    CHECK(s.floating().size() == KiteSim::kMaxFloating);     // the pool is capped

    s.reset(960.0f, 540.0f, 0.0f);                           // a new round clears the sky
    CHECK(s.floating().size() == 0);
}

static void test_catch_and_score() {
    KiteSim s = make_arena_sim(4);
    CHECK(s.score() == 0);

    s.spawn_ribbon(960.0f, 540.0f, 0.0f, 0.0f, 1);           // right on the kite
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.tail().length() == 1 && s.floating().size() == 0);
    CHECK(s.score() == 1);                                   // 1 point x tail length 1
    CHECK(s.tail().list().getTail()->data.points == 1);

    s.spawn_ribbon(970.0f, 545.0f, 0.0f, 0.0f, 3);           // inside the catch radius
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.tail().length() == 2);
    CHECK(s.score() == 1 + 3 * 2);                           // 3 points x tail length 2
    CHECK(s.tail().list().getTail()->data.points == 3);

    s.spawn_ribbon(960.0f + KiteSim::kCatchRadius + 5.0f, 540.0f, 0.0f, 0.0f, 2);  // just out of reach
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.tail().length() == 2 && s.floating().size() == 1);

    // a snip lowers the multiplier for the next catch
    Tail::List dropped;
    CHECK(s.tail().cut_middle(dropped));
    CHECK(s.tail().length() == 1);
    s.spawn_ribbon(960.0f, 540.0f, 0.0f, 0.0f, 2);
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.score() == 7 + 2 * 2);

    s.reset(960.0f, 540.0f, 0.0f);                           // a new round starts from 0
    CHECK(s.score() == 0);
}

static void test_heavy_kite_stays_inside() {
    // 14 ribbons: turning slows to ~95 deg/s, too slow to escape the edge margin
    // by steering alone. The arena edge must still hold the kite.
    KiteSim s = make_sim(260.0f, 220.0f);
    s.set_arena(1920.0f, 820.0f);
    s.reset(960.0f, 400.0f, 180.0f);                         // heading straight down at the roofline
    for (int i = 0; i < 14; ++i) s.add_ribbon(1);
    bool inside = true;
    int on_edge = 0;
    float travelled = 0.0f;
    float px = s.state().x, py = s.state().y;
    for (int i = 0; i < 1800; ++i) {
        s.step(1.0f / 60.0f, 0.0f);
        const auto& st = s.state();
        inside = inside && st.x >= 0.0f && st.x <= 1920.0f && st.y >= 0.0f && st.y <= 820.0f;
        if (st.x <= 0.0f || st.x >= 1920.0f || st.y <= 0.0f || st.y >= 820.0f) on_edge++;
        travelled += dist(st.x, st.y, px, py);
        px = st.x;
        py = st.y;
    }
    CHECK(inside);
    // ...and it is not stuck: it keeps flying (30 s at 260/s is 7800 units of
    // path) and spends most of the time away from the hard edge.
    CHECK(travelled > 5000.0f);
    CHECK(on_edge < 1800 / 4);
}

// ---------------------------------------------------------------- Snip (M3 task 3.3)

static void test_snip_middle() {
    const int base = dsa::live_allocations();
    {
        KiteSim s = make_arena_sim(11);
        CHECK(s.snip() == 0);                                // no tail: nothing to snip
        s.add_ribbon(1);
        CHECK(s.snip() == 0);                                // one ribbon: nothing behind it
        for (int i = 0; i < 5; ++i) s.add_ribbon(2);         // 6 ribbons
        const float slow = s.effective_turn_speed_deg();
        CHECK(s.snip() == 3);                                // Space drops the back half
        CHECK(s.tail().length() == 3 && s.decoys().size() == 3);
        CHECK(s.effective_turn_speed_deg() > slow);          // lighter kite turns faster
        CHECK(s.snips() == 1);
        CHECK(s.decoys().get(0).points == 2);
    }
    CHECK(dsa::live_allocations() == base);                  // decoy nodes were freed, nothing leaked
}

static void test_snip_at_ribbon() {
    KiteSim s = make_arena_sim(12);
    for (int i = 0; i < 5; ++i) s.add_ribbon(1);
    CHECK(s.snip_at(1) == 3);                                // keep ribbons 0..1, drop 2..4
    CHECK(s.tail().length() == 2 && s.decoys().size() == 3);
    CHECK(s.snip_at(1) == 0);                                // ribbon 1 is now the last one
    CHECK(s.snip_at(7) == 0 && s.snip_at(-1) == 0);          // no such ribbon
    CHECK(s.tail().length() == 2 && s.snips() == 1);
}

static void test_ribbon_under_point() {
    KiteSim s = make_arena_sim(13);
    s.set_speed(100.0f);
    for (int i = 0; i < 4; ++i) s.add_ribbon(1);
    run(s, 2.0f);                                            // let the tail stretch out
    const Tail::Node* r2 = s.tail().node_at(2);
    CHECK(s.ribbon_at(r2->data.x + 3.0f, r2->data.y - 2.0f) == 2);
    CHECK(s.ribbon_at(-500.0f, -500.0f) == -1);              // empty sky
}

static void test_decoys_fall_and_clear() {
    KiteSim s = make_arena_sim(14);
    for (int i = 0; i < 6; ++i) s.add_ribbon(1);
    s.snip();
    const float y0 = s.decoys().get(0).y;
    run(s, 0.5f);
    CHECK(s.decoys().size() == 3 && s.decoys().get(0).y > y0);   // tumbling down
    run(s, 6.0f);
    CHECK(s.decoys().size() == 0);                            // fell out of the sky and were removed

    for (int i = 0; i < 6; ++i) s.add_ribbon(1);
    s.snip();
    s.reset(960.0f, 540.0f, 0.0f);                            // a new round clears decoys too
    CHECK(s.decoys().size() == 0 && s.snips() == 0);
}

static void test_decoy_pool_capped() {
    // no arena: decoys never fall out of the sky, so the pool itself must stop growing
    const int base = dsa::live_allocations();
    {
        KiteSim s = make_sim(0.0f, 90.0f);
        for (int round = 0; round < 20; ++round) {
            for (int i = 0; i < 6; ++i) s.add_ribbon(1);
            s.snip();
        }
        CHECK(s.decoys().size() == KiteSim::kMaxDecoys);
        CHECK(s.snips() == 20);                              // every snip still counted
    }
    CHECK(dsa::live_allocations() == base);
}

static void test_snip_first_and_after_catch() {
    KiteSim s = make_arena_sim(15);
    for (int i = 0; i < 4; ++i) s.add_ribbon(1);
    CHECK(s.snip_at(0) == 3);                                // cut right behind the kite
    CHECK(s.tail().length() == 1);

    // catch more ribbons after a snip: their stored indices continue from 1,
    // so a later cut keeps the right count (the O(1) path relies on this)
    s.spawn_ribbon(960.0f, 540.0f, 0.0f, 0.0f, 2);
    s.step(1.0f / 60.0f, 0.0f);
    s.spawn_ribbon(960.0f, 540.0f, 0.0f, 0.0f, 3);
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.tail().length() == 3 && s.tail().node_at(2)->data.index == 2);
    CHECK(s.snip_at(1) == 1);                                // keep 0..1, drop the new ribbon 2
    CHECK(s.tail().length() == 2 && s.decoys().size() == 4);
    CHECK(s.decoys().get(3).points == 3);
}

// ---------------------------------------------------------------- Gusts (M3 task 3.4)

static void test_gust_forecast_fills() {
    KiteSim none = make_sim(0.0f, 90.0f);                    // no arena: no weather
    run(none, 1.0f);
    CHECK(none.gusts().size() == 0);

    KiteSim s = make_arena_sim(21);
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.gusts().size() >= KiteSim::kGustLookahead);       // always at least 5 lined up
    CHECK(s.time_to_next_gust() > 0.0f);
    bool ok = true;
    for (int i = 0; i < s.gusts().size(); ++i) {
        const KiteSim::Gust g = s.gusts().peek(i);
        ok = ok && (g.dir == -1 || g.dir == 1) && g.strength >= 120.0f && g.strength <= 220.0f;
    }
    CHECK(ok);
}

static void test_gusts_arrive_in_order() {
    KiteSim s = make_arena_sim(22);
    s.step(1.0f / 60.0f, 0.0f);
    const KiteSim::Gust first = s.gusts().peek(0);
    const KiteSim::Gust second = s.gusts().peek(1);
    run(s, s.time_to_next_gust() + 0.05f);                   // wait for the first arrival
    CHECK(s.gusts_arrived() == 1 && s.gust_active());
    CHECK(s.active_gust().dir == first.dir && s.active_gust().strength == first.strength);
    CHECK(s.gusts().peek(0).dir == second.dir && s.gusts().peek(0).strength == second.strength);  // FIFO
    CHECK(s.gusts().size() >= KiteSim::kGustLookahead);       // refilled at the back
    run(s, KiteSim::kGustDuration + 0.1f);
    CHECK(!s.gust_active());                                 // it blows for 1.5 s, then stops
}

static void test_gust_pushes_kite() {
    KiteSim s = make_arena_sim(23);                           // kite parked at (960, 540), speed 0
    s.step(1.0f / 60.0f, 0.0f);
    const KiteSim::Gust g = s.gusts().peek(0);
    run(s, s.time_to_next_gust() + 0.02f);
    const float x0 = s.state().x;
    run(s, 1.0f);                                            // inside the 1.5 s gust
    const float moved = s.state().x - x0;
    CHECK(moved * g.dir > 0.0f);                             // pushed the way the gust blows
    CHECK(std::fabs(moved) > g.strength * 0.9f && std::fabs(moved) < g.strength * 1.1f);  // ~strength px/s
    run(s, 1.0f);                                            // gust over
    const float x1 = s.state().x;
    run(s, 0.5f);
    CHECK(near(s.state().x, x1, 0.01f));                     // no push between gusts
}

static void test_gusts_deterministic_and_reset() {
    KiteSim a = make_arena_sim(24), b = make_arena_sim(24);
    run(a, 12.0f); run(b, 12.0f);
    CHECK(a.gusts_arrived() == b.gusts_arrived() && a.gusts_arrived() >= 1);
    CHECK(a.state().x == b.state().x && a.time_to_next_gust() == b.time_to_next_gust());
    a.reset(960.0f, 540.0f, 0.0f);
    CHECK(a.gusts().size() == 0 && a.gusts_arrived() == 0 && !a.gust_active());
}

// ---------------------------------------------------------------- Rivals (M3 task 3.5)

static KiteSim make_rival_sim(std::uint32_t seed) {
    KiteSim s = make_arena_sim(seed);                        // kite parked at (960, 540)
    s.set_rivals_enabled(true);
    return s;
}

static void test_rivals_arrive_over_time() {
    KiteSim off = make_arena_sim(31);                        // rivals are off unless the game turns them on
    run(off, 5.0f);
    CHECK(off.rivals().size() == 0);

    // the schedule: 0, then 1 after a calm start, 2 at 45 s, 3 at 90 s, never more
    CHECK(KiteSim::rivals_wanted(KiteSim::kRivalFirstAt - 0.1f) == 0);
    CHECK(KiteSim::rivals_wanted(KiteSim::kRivalFirstAt + 0.1f) == 1);
    CHECK(KiteSim::rivals_wanted(KiteSim::kRivalSecondAt + 0.1f) == 2);
    CHECK(KiteSim::rivals_wanted(KiteSim::kRivalThirdAt + 0.1f) == KiteSim::kMaxRivals);
    CHECK(KiteSim::rivals_wanted(1000.0f) == KiteSim::kMaxRivals);

    // and the live sim follows it
    KiteSim s = make_rival_sim(31);
    run(s, KiteSim::kRivalFirstAt - 0.2f);
    CHECK(s.rivals().size() == 0);                           // a calm start
    run(s, 0.4f);
    CHECK(s.rivals().size() == 1);
    bool capped = true;
    for (int i = 0; i < 120 * 60; ++i) {                     // even if the kite gets knocked out, never more than 3
        s.step(1.0f / 60.0f, 0.0f);
        capped = capped && s.rivals().size() <= KiteSim::kMaxRivals;
    }
    CHECK(capped);
}

static void test_rival_prefers_decoy() {
    KiteSim s = make_rival_sim(32);
    for (int i = 0; i < 2; ++i) s.add_ribbon(1);
    s.snip();                                                // one decoy right next to the kite
    s.spawn_rival(500.0f, 200.0f, 90.0f);                    // about as far from the decoy as from the kite
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.rivals().get(0).target_kind == KiteSim::kTargetDecoy);   // cost = distance / 3 beats distance / 1
}

static void test_rivals_spread_over_decoys() {
    KiteSim s = make_rival_sim(33);
    for (int i = 0; i < 2; ++i) s.add_ribbon(1);
    s.snip();                                                // exactly one decoy
    s.spawn_rival(500.0f, 200.0f, 90.0f);
    s.spawn_rival(1400.0f, 200.0f, 270.0f);
    s.step(1.0f / 60.0f, 0.0f);
    const int a = s.rivals().get(0).target_kind, b = s.rivals().get(1).target_kind;
    CHECK(a != b);                                           // one takes the bait, the next-best (heap pop) is the kite
    CHECK(a == KiteSim::kTargetDecoy || b == KiteSim::kTargetDecoy);
}

static void test_rival_eats_decoy() {
    KiteSim s = make_rival_sim(34);
    for (int i = 0; i < 2; ++i) s.add_ribbon(1);
    s.snip();
    const KiteSim::Floating d = s.decoys().get(0);
    s.spawn_rival(d.x, d.y, 0.0f);                           // right on the bait
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.decoys().size() == 0);                           // eaten
    CHECK(s.rivals().get(0).pause > 0.0f);                   // and busy chewing for a moment
    const float rx = s.rivals().get(0).x;
    run(s, 1.0f);
    CHECK(near(s.rivals().get(0).x, rx, 0.01f));             // does not move while paused
}

static void test_rival_hits_cost_hearts() {
    KiteSim s = make_rival_sim(35);
    CHECK(s.hearts() == KiteSim::kHearts && !s.game_over());
    s.spawn_rival(960.0f, 540.0f, 0.0f);                     // right on the kite
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.hearts() == KiteSim::kHearts - 1 && s.invulnerable());
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.hearts() == KiteSim::kHearts - 1);               // no double hit while flashing

    for (int k = 0; k < 2; ++k) {                            // two more hits after the safe time
        s.clear_rivals();                                    // only the new rival can hit
        run(s, KiteSim::kInvulnTime + 0.1f);
        CHECK(s.hearts() == KiteSim::kHearts - 1 - k);       // nothing hit during the wait
        s.spawn_rival(s.state().x, s.state().y, 0.0f);
        s.step(1.0f / 60.0f, 0.0f);
        CHECK(s.hearts() == KiteSim::kHearts - 2 - k);       // this rival cost exactly one heart
    }
    CHECK(s.hearts() == 0 && s.game_over());
    const float x = s.state().x;
    const int score = s.score();
    s.set_speed(300.0f);
    run(s, 1.0f);
    CHECK(s.state().x == x && s.score() == score);           // game over: nothing moves
}

static void test_safe_time_after_hit() {
    // two rivals touch the kite in the same step: the safe time means one heart, not two
    KiteSim s = make_rival_sim(38);
    s.spawn_rival(960.0f, 540.0f, 0.0f);
    s.spawn_rival(962.0f, 538.0f, 90.0f);
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.hearts() == KiteSim::kHearts - 1);
}

static void test_rival_cuts_tail() {
    KiteSim s = make_rival_sim(36);
    s.set_speed(150.0f);
    for (int i = 0; i < 6; ++i) s.add_ribbon(1);
    run(s, 1.5f);                                            // stretch the tail out behind the kite
    const Tail::Node* r3 = s.tail().node_at(3);
    s.spawn_rival(r3->data.x, r3->data.y, 90.0f);
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.tail().length() == 4);                           // cut right after the touched ribbon
    CHECK(s.decoys().size() == 2);
    CHECK(s.hearts() == KiteSim::kHearts);                   // a tail hit does not cost a heart
}

static void test_rivals_reset_and_deterministic() {
    KiteSim a = make_rival_sim(37), b = make_rival_sim(37);
    a.set_speed(260.0f); b.set_speed(260.0f);
    run(a, 20.0f); run(b, 20.0f);
    CHECK(a.rivals().size() == b.rivals().size() && a.rivals().size() >= 1);
    CHECK(a.rivals().get(0).x == b.rivals().get(0).x && a.hearts() == b.hearts());
    a.reset(960.0f, 540.0f, 0.0f);
    CHECK(a.rivals().size() == 0 && a.hearts() == KiteSim::kHearts && !a.game_over() && !a.invulnerable());
}

// ---------------------------------------------------------------- Demo + telemetry (M3 task 3.6)

static void test_demo_setup() {
    KiteSim s = make_rival_sim(41);
    s.add_ribbon(1);
    s.demo_setup();                                          // F2: the class demo's starting state
    CHECK(s.tail().length() == KiteSim::kDemoRibbons);
    CHECK(s.rivals().size() == 2);
    CHECK(near(s.effective_turn_speed_deg(), 220.0f * Tail::kMinTurnFactor));   // heavy and sluggish
    CHECK(s.hearts() == KiteSim::kHearts && !s.game_over());
    CHECK(s.snip() == KiteSim::kDemoRibbons / 2);             // Space drops half...
    CHECK(s.effective_turn_speed_deg() > 220.0f * Tail::kMinTurnFactor);        // ...and the kite gets nimble
}

static void test_live_blocks_match_telemetry() {
    // F3 shows live_allocations next to what the sim should own: tail nodes plus
    // one array per non-empty pool. Equal means no leak.
    const int base = dsa::live_allocations();
    {
        KiteSim s = make_rival_sim(42);
        s.set_speed(220.0f);
        CHECK(s.expected_live_blocks() == dsa::live_allocations() - base);
        run(s, 6.0f);
        for (int i = 0; i < 8; ++i) s.add_ribbon(2);
        s.snip();
        run(s, 2.0f);
        CHECK(s.expected_live_blocks() == dsa::live_allocations() - base);
    }
    CHECK(dsa::live_allocations() == base);
}

static void test_heap_picks_counted() {
    KiteSim s = make_rival_sim(43);
    CHECK(s.heap_picks() == 0);
    s.spawn_rival(500.0f, 200.0f, 90.0f);
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.heap_picks() == 1);                              // one MinHeap build + pop per retarget
    run(s, 1.0f);
    CHECK(s.heap_picks() >= 4);                              // every 0.25 s
}

// ---------------------------------------------------------------- Determinism (M3 task 3.7)

static void play(KiteSim& s) {
    // a scripted player: weave left and right, catch a ribbon every 2 s (one is
    // dropped right on the kite), snip every 8 s
    for (int i = 0; i < 60 * 60; ++i) {
        if (i % 120 == 0) s.spawn_ribbon(s.state().x, s.state().y, 0.0f, 0.0f, 1 + (i / 120) % 3);
        const float steer = (i % 240 < 120) ? 0.7f : -0.7f;
        s.step(1.0f / 60.0f, steer);
        if (i % 480 == 479) s.snip();
    }
}

static void test_same_seed_same_game() {
    KiteSim a = make_rival_sim(44), b = make_rival_sim(44), c = make_rival_sim(45);
    a.set_speed(260.0f); b.set_speed(260.0f); c.set_speed(260.0f);
    play(a); play(b); play(c);
    CHECK(a.rivals().size() >= 1 && a.heap_picks() > 0);     // the game really had rivals...
    CHECK(a.snips() > 0 && a.score() > 0);                   // ...catches and snips in it
    CHECK(a.score() == b.score() && a.hearts() == b.hearts() && a.snips() == b.snips());
    CHECK(a.tail().length() == b.tail().length() && a.state().x == b.state().x && a.state().y == b.state().y);
    CHECK(a.score() != c.score() || a.state().x != c.state().x);   // another seed is another game
}

// ---------------------------------------------------------------- Review fixes (M3)

// One clean hit: only this rival is in the sky, it starts on the kite.
static void hit_once(KiteSim& s) {
    s.clear_rivals();
    s.spawn_rival(s.state().x, s.state().y, 0.0f);
    s.step(1.0f / 60.0f, 0.0f);
    s.clear_rivals();                                        // it must not hit again later
}

static void test_game_over_freezes_snips() {
    KiteSim s = make_rival_sim(51);
    for (int k = 0; k < KiteSim::kHearts; ++k) {
        hit_once(s);
        run(s, KiteSim::kInvulnTime + 0.1f);
        s.clear_rivals();
    }
    CHECK(s.game_over() && s.hearts() == 0);
    for (int i = 0; i < 6; ++i) s.add_ribbon(1);             // a full tail to (not) snip
    const int len = s.tail().length(), snips = s.snips(), decoys = s.decoys().size();
    CHECK(len == 6);
    CHECK(s.snip() == 0);                                    // Space does nothing once it is over
    CHECK(s.snip_at(0) == 0);                                // nor does a click
    CHECK(s.tail().length() == len && s.snips() == snips && s.decoys().size() == decoys);
}

static void test_game_over_stops_collisions() {
    // the last heart goes; a second rival in the same step must not also cut the tail
    KiteSim s = make_rival_sim(52);
    s.set_speed(150.0f);
    for (int i = 0; i < 6; ++i) s.add_ribbon(1);
    for (int k = 0; k < KiteSim::kHearts - 1; ++k) {         // down to one heart
        hit_once(s);
        run(s, KiteSim::kInvulnTime + 0.1f);
        s.clear_rivals();
    }
    CHECK(s.hearts() == 1 && !s.game_over() && s.tail().length() == 6);
    // the killing rival first, then a tail-cutter, both in the same step
    const int len = s.tail().length();
    const Tail::Node* r3 = s.tail().node_at(3);
    CHECK(r3 != nullptr);
    s.clear_rivals();
    s.spawn_rival(s.state().x, s.state().y, 0.0f);           // takes the last heart
    s.spawn_rival(r3->data.x, r3->data.y, 90.0f);            // would cut the tail in the same loop
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.game_over());
    CHECK(s.tail().length() == len);                         // the round froze before the cut
}

static void test_rivals_repick_when_decoy_falls_out() {
    // a short sky so decoys fall out fast; the only rival is far away and cannot eat them
    KiteSim s = make_sim(0.0f, 220.0f);
    s.set_arena(1920.0f, 620.0f);
    s.reset(960.0f, 560.0f, 0.0f);
    s.set_seed(53);
    s.set_rivals_enabled(true);
    for (int i = 0; i < 6; ++i) s.add_ribbon(1);
    s.snip();                                                // 3 decoys, each with its own fall speed
    s.spawn_rival(100.0f, 100.0f, 90.0f);
    s.step(1.0f / 60.0f, 0.0f);
    bool every_removal_repicked = true;
    int removals = 0;
    for (int i = 0; i < 120 && s.decoys().size() > 0; ++i) {
        const int decoys = s.decoys().size(), picks = s.heap_picks();
        s.step(1.0f / 60.0f, 0.0f);
        if (s.decoys().size() < decoys) {
            removals++;
            every_removal_repicked = every_removal_repicked && s.heap_picks() > picks;
        }
    }
    CHECK(removals >= 1 && s.decoys().size() == 0);
    CHECK(every_removal_repicked);                           // slots moved, so the rival re-picked at once
}

static void test_long_step_handles_every_gust() {
    KiteSim s = make_arena_sim(61);
    s.step(1.0f / 60.0f, 0.0f);
    const float wait = s.time_to_next_gust() + 2.0f * KiteSim::kGustGapMax + 0.1f;
    s.step(wait, 0.0f);                                      // one huge frame (a stall)
    CHECK(s.gusts_arrived() >= 3);                           // every gust due in that time arrived
    CHECK(s.time_to_next_gust() > 0.0f);                     // and the countdown is in the future again
    CHECK(s.gusts().size() >= KiteSim::kGustLookahead);
}

static void test_reset_mid_gust_clears_it() {
    KiteSim s = make_arena_sim(62);
    s.step(1.0f / 60.0f, 0.0f);
    run(s, s.time_to_next_gust() + 0.1f);
    CHECK(s.gust_active());
    s.reset(960.0f, 540.0f, 0.0f);
    const KiteSim::Gust fresh;
    CHECK(!s.gust_active());
    CHECK(s.active_gust().dir == fresh.dir && s.active_gust().strength == fresh.strength);  // nothing stale left
}

static void test_gust_tier() {
    // the 120..220 strength band split into thirds: 1, 2 or 3 chevrons on the HUD
    CHECK(KiteSim::gust_tier(KiteSim::kGustMin) == 1);
    CHECK(KiteSim::gust_tier(150.0f) == 1);
    CHECK(KiteSim::gust_tier(160.0f) == 2);
    CHECK(KiteSim::gust_tier(190.0f) == 3);
    CHECK(KiteSim::gust_tier(KiteSim::kGustMax) == 3);
    CHECK(KiteSim::gust_tier(5.0f) == 1 && KiteSim::gust_tier(999.0f) == 3);   // clamped
}

static void test_demo_is_a_clean_start() {
    // pressed late in a messy round: past 90 s, decoys falling, a score, maybe game over
    KiteSim s = make_rival_sim(63);
    s.set_speed(260.0f);
    for (int i = 0; i < 6; ++i) s.add_ribbon(2);
    s.snip();
    run(s, 95.0f);
    s.demo_setup();
    CHECK(s.decoys().size() == 0 && s.floating().size() == 0);   // no leftover bait or sky ribbons
    CHECK(s.score() == 0 && s.snips() == 0);
    CHECK(s.tail().length() == KiteSim::kDemoRibbons && !s.game_over());
    s.step(1.0f / 60.0f, 0.0f);
    CHECK(s.rivals().size() == 2);                           // the schedule does not add a third
}

int main() {    test_flight();
    test_steering();
    test_steer_toward();
    test_steer_for_input();
    test_reset_wraps_heading();
    test_reset_and_determinism();
    test_non_finite_input();
    test_tail_basics();
    test_turn_factor();
    test_tail_follows_kite();
    test_tail_slows_turning();
    test_tail_cut();
    test_tail_cut_middle();
    test_tail_ignores_bad_anchor();
    test_reset_clears_tail();
    test_rng();
    test_arena_steers_back();
    test_floating_spawn();
    test_floating_despawn_and_reset();
    test_catch_and_score();
    test_heavy_kite_stays_inside();
    test_snip_middle();
    test_snip_at_ribbon();
    test_ribbon_under_point();
    test_decoys_fall_and_clear();
    test_decoy_pool_capped();
    test_snip_first_and_after_catch();
    test_gust_forecast_fills();
    test_gusts_arrive_in_order();
    test_gust_pushes_kite();
    test_gusts_deterministic_and_reset();
    test_rivals_arrive_over_time();
    test_rival_prefers_decoy();
    test_rivals_spread_over_decoys();
    test_rival_eats_decoy();
    test_rival_hits_cost_hearts();
    test_safe_time_after_hit();
    test_rival_cuts_tail();
    test_rivals_reset_and_deterministic();
    test_demo_setup();
    test_live_blocks_match_telemetry();
    test_heap_picks_counted();
    test_same_seed_same_game();
    test_game_over_freezes_snips();
    test_game_over_stops_collisions();
    test_rivals_repick_when_decoy_falls_out();
    test_long_step_handles_every_gust();
    test_reset_mid_gust_clears_it();
    test_gust_tier();
    test_demo_is_a_clean_start();
    // Leak check: KiteSim owns the tail LinkedList (later also the gust Queue and pools),
    // so every node the tests made must be freed by now.
    CHECK(dsa::live_allocations() == 0);

    std::printf("%d checks, %d failed, live_allocations = %d\n", g_checks, g_fails, dsa::live_allocations());
    return g_fails == 0 ? 0 : 1;
}
