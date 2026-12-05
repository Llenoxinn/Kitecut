#pragma once

// KiteWorld: the thin Godot-facing node. It owns a KiteSim (pure C++ in core/sim/)
// and holds no game rules of its own. Godot scripts call set_input() and step()
// each physics frame, then read get_snapshot() to draw.

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <cmath>

#include "sim/KiteSim.hpp"

class KiteWorld : public godot::Node {
    GDCLASS(KiteWorld, godot::Node)

    KiteSim sim_;
    float steer_ = 0.0f;
    bool mouse_active_ = false;
    godot::Vector2 mouse_pos_;

protected:
    static void _bind_methods();

public:
    KiteWorld();

    // steer: -1 (left) .. 1 (right) from the keyboard. If steer is not 0 it wins.
    // Otherwise, when mouse_active is true, the kite steers toward mouse_pos (world coordinates).
    void set_input(float steer, bool mouse_active, godot::Vector2 mouse_pos);
    void reset(float x, float y, float heading_deg);
    void step(double delta);  // emits score_changed(score) when a catch changed the score

    // Snipping. Each emits tail_snipped(count) when ribbons actually dropped and returns count.
    int snip();                           // Space: cut after the middle ribbon
    int snip_at_point(godot::Vector2 p);  // click: cut after the tail ribbon under p (if any)

    // Gust HUD data: [time_to_next, active(0/1), active_dir, dir0, tier0, dir1, tier1, dir2, tier2]
    // (tier = 1..3 strength chevrons, computed in C++ by KiteSim::gust_tier)
    // (the next 3 gusts, front first; fewer pairs if fewer are queued).
    godot::PackedFloat32Array get_gust_forecast() const;

    // Rivals and hearts. step() emits hit_taken(hearts) when a heart is lost and
    // game_over(score) once when the last one goes.
    void set_rivals_enabled(bool on);
    int get_hearts() const;
    bool is_invulnerable() const;
    bool is_game_over() const;

    // F2: the class demo's starting state (14-ribbon tail, 2 rivals, full hearts).
    void demo_setup();
    // F3: live data-structure numbers, e.g. tail_length, sky_capacity, gusts_queued,
    // heap_picks, live_blocks vs expected_blocks (equal = no leaks).
    godot::Dictionary get_telemetry() const;

    void set_arena(float w, float h);
    void set_seed(int seed);
    int get_score() const;

    // One row of 6 floats per thing on screen: kind, id, x, y, angle_deg, state.
    //   kind 0 = player's kite   (angle = heading, state 0)
    //   kind 1 = tail ribbon     (id = index from the kite, angle = toward the one ahead, state = points)
    //   kind 2 = sky ribbon      (id = pool slot, angle 0, state = points)
    //   kind 3 = falling decoy   (id = pool slot, angle 0, state = points)
    //   kind 4 = rival kite      (id = slot, angle = heading, state = 1 while paused/chewing)
    godot::PackedFloat32Array get_snapshot() const;

    void set_speed(float p_speed);
    float get_speed() const;
    void set_turn_speed_deg(float p_deg);
    float get_turn_speed_deg() const;
};
