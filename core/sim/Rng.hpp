// core/sim/Rng.hpp - tiny seeded random numbers (xorshift32). Pure C++17.
// The sim never uses rand() or the clock, so the same seed and inputs always
// give the same game (rule P4).
#pragma once
#include <cstdint>

class Rng {
    std::uint32_t s_ = 2463534242u;

public:
    explicit Rng(std::uint32_t seed = 2463534242u) { set_seed(seed); }

    // xorshift gets stuck at 0, so seed 0 is replaced by a fixed non-zero value.
    void set_seed(std::uint32_t seed) { s_ = seed ? seed : 2463534242u; }

    std::uint32_t next() {
        s_ ^= s_ << 13;
        s_ ^= s_ >> 17;
        s_ ^= s_ << 5;
        return s_;
    }

    // Uniform float in [0, 1).
    float unit() { return static_cast<float>(next() >> 8) / 16777216.0f; }

    // Uniform float in [lo, hi).
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }

    // true with probability p (0..1).
    bool chance(float p) { return unit() < p; }
};
