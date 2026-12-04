#include "kite_world.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

KiteWorld::KiteWorld() {
    sim_.reset(0.0f, 0.0f, 0.0f);
    sim_.set_speed(260.0f);
    sim_.set_turn_speed_deg(220.0f);
}

void KiteWorld::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_input", "steer", "mouse_active", "mouse_pos"), &KiteWorld::set_input);
    ClassDB::bind_method(D_METHOD("reset", "x", "y", "heading_deg"), &KiteWorld::reset);
    ClassDB::bind_method(D_METHOD("step", "delta"), &KiteWorld::step);
    ClassDB::bind_method(D_METHOD("get_snapshot"), &KiteWorld::get_snapshot);

    ClassDB::bind_method(D_METHOD("set_speed", "speed"), &KiteWorld::set_speed);
    ClassDB::bind_method(D_METHOD("get_speed"), &KiteWorld::get_speed);
    ClassDB::bind_method(D_METHOD("set_turn_speed_deg", "turn_speed_deg"), &KiteWorld::set_turn_speed_deg);
    ClassDB::bind_method(D_METHOD("get_turn_speed_deg"), &KiteWorld::get_turn_speed_deg);

    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed"), "set_speed", "get_speed");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "turn_speed_deg"), "set_turn_speed_deg", "get_turn_speed_deg");
}

void KiteWorld::set_input(float steer, bool mouse_active, Vector2 mouse_pos) {
    steer_ = steer;
    mouse_active_ = mouse_active;
    mouse_pos_ = mouse_pos;
}

void KiteWorld::reset(float x, float y, float heading_deg) {
    sim_.reset(x, y, heading_deg);
}

void KiteWorld::step(double delta) {
    float steer = steer_;
    if (steer == 0.0f && mouse_active_) {
        steer = sim_.steer_toward(mouse_pos_.x, mouse_pos_.y);
    }
    sim_.step(static_cast<float>(delta), steer);
}

PackedFloat32Array KiteWorld::get_snapshot() const {
    PackedFloat32Array out;
    const KiteSim::State &s = sim_.state();
    out.push_back(0.0f);  // kind: player kite
    out.push_back(0.0f);  // id
    out.push_back(s.x);
    out.push_back(s.y);
    out.push_back(s.heading_deg);
    out.push_back(0.0f);  // state
    return out;
}

void KiteWorld::set_speed(float p_speed) {
    sim_.set_speed(p_speed);
}

float KiteWorld::get_speed() const {
    return sim_.speed();
}

void KiteWorld::set_turn_speed_deg(float p_deg) {
    sim_.set_turn_speed_deg(p_deg);
}

float KiteWorld::get_turn_speed_deg() const {
    return sim_.turn_speed_deg();
}
