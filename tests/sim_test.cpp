// tests/sim_test.cpp - tests for core/sim/KiteSim.hpp
// Build: g++ -std=c++17 -Wall -Wextra -Werror tests/sim_test.cpp -o sim_test && ./sim_test
#define DSA_VERIFY_SPLIT  // keep the debug keep_count check on in every sim test
#include <cmath>
#include <cstdio>
#include <limits>

#include "../core/dsa/Live.hpp"
#include "../core/sim/KiteSim.hpp"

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

int main() {
    test_flight();
    test_steering();
    test_steer_toward();
    test_steer_for_input();
    test_reset_wraps_heading();
    test_reset_and_determinism();
    test_non_finite_input();
    // Standing leak check: trivially true in M2 (KiteSim owns no core/dsa structures yet),
    // it starts to matter in M3 when the sim holds the tail LinkedList, gust Queue and pools.
    CHECK(dsa::live_allocations() == 0);

    std::printf("%d checks, %d failed, live_allocations = %zu\n", g_checks, g_fails, dsa::live_allocations());
    return g_fails == 0 ? 0 : 1;
}
