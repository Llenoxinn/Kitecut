#pragma once

// KiteWorld: the thin Godot-facing node. It owns a KiteSim (pure C++ in core/sim/)
// and holds no game rules of its own. Godot scripts call set_input() and step()
// each physics frame, then read get_snapshot() to draw.

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/vector2.hpp>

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
    void step(double delta);

    // One row of 6 floats per thing on screen: kind, id, x, y, heading_deg, state.
    // kind 0 = the player's kite.
    godot::PackedFloat32Array get_snapshot() const;

    void set_speed(float p_speed);
    float get_speed() const;
    void set_turn_speed_deg(float p_deg);
    float get_turn_speed_deg() const;
};
