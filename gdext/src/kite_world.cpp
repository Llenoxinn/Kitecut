#include "kite_world.h"

#include <godot_cpp/core/class_db.hpp>

#include <cstdint>

#include "dsa/Live.hpp"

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
    ClassDB::bind_method(D_METHOD("snip"), &KiteWorld::snip);
    ClassDB::bind_method(D_METHOD("snip_at_point", "p"), &KiteWorld::snip_at_point);
    ClassDB::bind_method(D_METHOD("get_gust_forecast"), &KiteWorld::get_gust_forecast);
    ClassDB::bind_method(D_METHOD("set_rivals_enabled", "on"), &KiteWorld::set_rivals_enabled);
    ClassDB::bind_method(D_METHOD("get_hearts"), &KiteWorld::get_hearts);
    ClassDB::bind_method(D_METHOD("is_invulnerable"), &KiteWorld::is_invulnerable);
    ClassDB::bind_method(D_METHOD("is_game_over"), &KiteWorld::is_game_over);
    ClassDB::bind_method(D_METHOD("demo_setup"), &KiteWorld::demo_setup);
    ClassDB::bind_method(D_METHOD("get_telemetry"), &KiteWorld::get_telemetry);
    ClassDB::bind_method(D_METHOD("set_arena", "w", "h"), &KiteWorld::set_arena);
    ClassDB::bind_method(D_METHOD("set_seed", "seed"), &KiteWorld::set_seed);
    ClassDB::bind_method(D_METHOD("get_score"), &KiteWorld::get_score);

    ClassDB::bind_method(D_METHOD("set_speed", "speed"), &KiteWorld::set_speed);
    ClassDB::bind_method(D_METHOD("get_speed"), &KiteWorld::get_speed);
    ClassDB::bind_method(D_METHOD("set_turn_speed_deg", "turn_speed_deg"), &KiteWorld::set_turn_speed_deg);
    ClassDB::bind_method(D_METHOD("get_turn_speed_deg"), &KiteWorld::get_turn_speed_deg);

    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed"), "set_speed", "get_speed");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "turn_speed_deg"), "set_turn_speed_deg", "get_turn_speed_deg");

    ADD_SIGNAL(MethodInfo("score_changed", PropertyInfo(Variant::INT, "score")));
    ADD_SIGNAL(MethodInfo("tail_snipped", PropertyInfo(Variant::INT, "count")));
    ADD_SIGNAL(MethodInfo("gust_arrived", PropertyInfo(Variant::INT, "dir"), PropertyInfo(Variant::FLOAT, "strength")));
    ADD_SIGNAL(MethodInfo("hit_taken", PropertyInfo(Variant::INT, "hearts")));
    ADD_SIGNAL(MethodInfo("game_over", PropertyInfo(Variant::INT, "score")));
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
    const float steer = sim_.steer_for_input(steer_, mouse_active_, mouse_pos_.x, mouse_pos_.y);
    const int before = sim_.score();
    const int gusts_before = sim_.gusts_arrived();
    const int hearts_before = sim_.hearts();
    const bool over_before = sim_.game_over();
    sim_.step(static_cast<float>(delta), steer);
    if (sim_.hearts() < hearts_before) {
        emit_signal("hit_taken", sim_.hearts());
    }
    if (sim_.game_over() && !over_before) {
        emit_signal("game_over", sim_.score());
    }
    if (sim_.score() != before) {
        emit_signal("score_changed", sim_.score());
    }
    if (sim_.gusts_arrived() != gusts_before) {
        emit_signal("gust_arrived", sim_.active_gust().dir, sim_.active_gust().strength);
    }
}

PackedFloat32Array KiteWorld::get_gust_forecast() const {
    PackedFloat32Array out;
    out.push_back(sim_.time_to_next_gust());
    out.push_back(sim_.gust_active() ? 1.0f : 0.0f);
    out.push_back(static_cast<float>(sim_.active_gust().dir));
    const Queue<KiteSim::Gust> &q = sim_.gusts();
    for (int i = 0; i < 3 && i < q.size(); i++) {
        const KiteSim::Gust g = q.peek(i);
        out.push_back(static_cast<float>(g.dir));
        out.push_back(static_cast<float>(KiteSim::gust_tier(g.strength)));
    }
    return out;
}

int KiteWorld::snip() {
    const int count = sim_.snip();
    if (count > 0) {
        emit_signal("tail_snipped", count);
    }
    return count;
}

int KiteWorld::snip_at_point(Vector2 p) {
    const int index = sim_.ribbon_at(p.x, p.y);
    const int count = index >= 0 ? sim_.snip_at(index) : 0;
    if (count > 0) {
        emit_signal("tail_snipped", count);
    }
    return count;
}

void KiteWorld::set_rivals_enabled(bool on) {
    sim_.set_rivals_enabled(on);
}

int KiteWorld::get_hearts() const {
    return sim_.hearts();
}

bool KiteWorld::is_invulnerable() const {
    return sim_.invulnerable();
}

bool KiteWorld::is_game_over() const {
    return sim_.game_over();
}

void KiteWorld::demo_setup() {
    sim_.demo_setup();
    emit_signal("hit_taken", sim_.hearts());  // hearts are full again: let the HUD know
    emit_signal("score_changed", sim_.score());  // and the score is back to 0
}

Dictionary KiteWorld::get_telemetry() const {
    Dictionary d;
    d["tail_length"] = sim_.tail().length();
    d["snips"] = sim_.snips();
    d["sky_size"] = sim_.floating().size();
    d["sky_capacity"] = sim_.floating().capacity();
    d["sky_resizes"] = sim_.floating().resizeCount();
    d["decoys"] = sim_.decoys().size();
    d["decoy_capacity"] = sim_.decoys().capacity();
    d["rivals"] = sim_.rivals().size();
    d["gusts_queued"] = sim_.gusts().size();
    d["gusts_arrived"] = sim_.gusts_arrived();
    d["heap_picks"] = sim_.heap_picks();
    d["live_blocks"] = dsa::live_allocations();
    d["expected_blocks"] = sim_.expected_live_blocks();
    return d;
}

void KiteWorld::set_arena(float w, float h) {
    sim_.set_arena(w, h);
}

void KiteWorld::set_seed(int seed) {
    sim_.set_seed(static_cast<std::uint32_t>(seed));
}

int KiteWorld::get_score() const {
    return sim_.score();
}

static void push_row(PackedFloat32Array &out, float kind, float id, float x, float y, float angle, float state) {
    out.push_back(kind);
    out.push_back(id);
    out.push_back(x);
    out.push_back(y);
    out.push_back(angle);
    out.push_back(state);
}

PackedFloat32Array KiteWorld::get_snapshot() const {
    PackedFloat32Array out;
    const KiteSim::State &s = sim_.state();
    push_row(out, 0.0f, 0.0f, s.x, s.y, s.heading_deg, 0.0f);

    // Tail ribbons: angle points from each ribbon toward the one ahead (or the anchor).
    const float kRadToDeg = 57.29578f;
    float ax = sim_.tail_anchor_x();
    float ay = sim_.tail_anchor_y();
    for (const Tail::Node *n = sim_.tail().list().getHead(); n; n = n->next) {
        const float angle = std::atan2(ax - n->data.x, -(ay - n->data.y)) * kRadToDeg;
        push_row(out, 1.0f, static_cast<float>(n->data.index), n->data.x, n->data.y, angle,
                static_cast<float>(n->data.points));
        ax = n->data.x;
        ay = n->data.y;
    }

    const VectorList<KiteSim::Floating> &sky = sim_.floating();
    for (int i = 0; i < sky.size(); i++) {
        push_row(out, 2.0f, static_cast<float>(i), sky.get(i).x, sky.get(i).y, 0.0f, static_cast<float>(sky.get(i).points));
    }

    const VectorList<KiteSim::Floating> &falling = sim_.decoys();
    for (int i = 0; i < falling.size(); i++) {
        push_row(out, 3.0f, static_cast<float>(i), falling.get(i).x, falling.get(i).y, 0.0f,
                static_cast<float>(falling.get(i).points));
    }

    const VectorList<KiteSim::Rival> &rivals = sim_.rivals();
    for (int i = 0; i < rivals.size(); i++) {
        const KiteSim::Rival &rv = rivals.get(i);
        push_row(out, 4.0f, static_cast<float>(i), rv.x, rv.y, rv.heading, rv.pause > 0.0f ? 1.0f : 0.0f);
    }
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
