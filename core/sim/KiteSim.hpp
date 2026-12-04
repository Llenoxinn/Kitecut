// core/sim/KiteSim.hpp - the kite's flight: constant speed along a heading that
// turns with the steer input. Pure C++17: no engine includes (rule P2).
//
// Screen convention: x grows to the right, y grows downward. Heading 0 degrees
// points up the screen (negative y), 90 points right (positive x), so a positive
// steer turns clockwise as seen on screen.
#pragma once
#include <cmath>

class KiteSim {
public:
    struct State {
        float x = 0.0f;
        float y = 0.0f;
        float heading_deg = 0.0f;  // always in [0, 360)
    };

private:
    State state_;
    float speed_ = 0.0f;           // units per second
    float turn_speed_deg_ = 220.0f;  // degrees per second at full steer

    static float wrap_deg(float deg) {
        float w = std::fmod(deg, 360.0f);
        if (w < 0.0f) w += 360.0f;
        if (w >= 360.0f) w = 0.0f;  // a tiny negative value can round up to exactly 360
        return w;
    }

public:
    void reset(float x, float y, float heading_deg) {
        state_.x = x;
        state_.y = y;
        state_.heading_deg = wrap_deg(heading_deg);
    }

    void set_speed(float units_per_second) { speed_ = units_per_second; }
    void set_turn_speed_deg(float deg_per_second) { turn_speed_deg_ = deg_per_second; }

    // Advance by dt seconds. steer is clamped to -1 (full left) .. +1 (full right).
    // A zero or negative dt changes nothing.
    void step(float dt, float steer) {
        if (dt <= 0.0f) return;
        if (steer > 1.0f) steer = 1.0f;
        if (steer < -1.0f) steer = -1.0f;

        state_.heading_deg = wrap_deg(state_.heading_deg + steer * turn_speed_deg_ * dt);

        const float kDegToRad = 3.14159265358979323846f / 180.0f;
        const float rad = state_.heading_deg * kDegToRad;
        state_.x += std::sin(rad) * speed_ * dt;
        state_.y -= std::cos(rad) * speed_ * dt;
    }

    const State& state() const { return state_; }
    float speed() const { return speed_; }
    float turn_speed_deg() const { return turn_speed_deg_; }
};
