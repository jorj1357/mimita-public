// Isolated RocketGPU full-state verification worker.
// Protocol: binary stdin, one segment per invocation, binary stdout.
#include "rocketgpu/rocketsim_compat.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

using rocketgpu::Vec3;
using rocketgpu::compat::Arena;
using rocketgpu::compat::ArenaConfig;
using rocketgpu::CarConfig;
using rocketgpu::CarControls;
using rocketgpu::Team;
using rocketgpu::compat::Car;
using rocketgpu::compat::GameMode;
using rocketgpu::BoostPadState;
using rocketgpu::MutatorConfig;

namespace {

struct Reader {
    std::istream& in;
    bool ok = true;
    void bytes(void* dst, size_t n) {
        if (!in.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(n)))
            ok = false;
    }
    uint8_t u8() { uint8_t v = 0; bytes(&v, 1); return v; }
    uint16_t u16() { uint16_t v = 0; bytes(&v, 2); return v; }
    int32_t i32() { int32_t v = 0; bytes(&v, 4); return v; }
    uint64_t u64() { uint64_t v = 0; bytes(&v, 8); return v; }
    float f32() { float v = 0; bytes(&v, 4); return v; }
    double f64() { double v = 0; bytes(&v, 8); return v; }
    Vec3 vec() { return Vec3{f32(), f32(), f32()}; }
    std::string str() {
        const int32_t n = i32();
        if (n < 0 || n > 1024 * 1024) {
            ok = false;
            return {};
        }
        std::string out(static_cast<size_t>(n), '\0');
        if (n) bytes(out.data(), static_cast<size_t>(n));
        return out;
    }
};

struct Writer {
    std::ostream& out;
    void bytes(const void* src, size_t n) {
        out.write(reinterpret_cast<const char*>(src),
                  static_cast<std::streamsize>(n));
    }
    void f32(float value) { bytes(&value, 4); }
    void vec(const Vec3& v) { f32(v.x); f32(v.y); f32(v.z); }
};

struct CarInput {
    uint32_t team = 0;
    CarConfig config;
};

CarConfig readConfig(Reader& r) {
    CarConfig c;
    c.hitbox_size = r.vec();
    c.hitbox_published = r.vec();
    c.hitbox_offset = r.vec();
    c.front_wheels_offset = r.vec();
    c.back_wheels_offset = r.vec();
    c.front_wheel_radius = r.f32();
    c.back_wheel_radius = r.f32();
    c.front_suspension_rest = r.f32();
    c.back_suspension_rest = r.f32();
    c.dodge_deadzone = r.f32();
    c.three_wheels = r.u8();
    c.body = r.u16();
    c.spawn_z = r.f32();
    for (float& value : c.steer_angle_curve_deg)
        value = r.f32();
    for (float& value : c.powerslide_steer_angle_curve_deg)
        value = r.f32();
    return c;
}

bool readFloatArray(const std::map<std::string, std::vector<uint8_t>>& state,
                    const std::string& key, size_t offset, float out[3]) {
    const auto it = state.find(key);
    if (it == state.end() || offset + 12 > it->second.size())
        return false;
    std::memcpy(out, it->second.data() + offset, 12);
    return true;
}

void writeBodies(Writer& w, const std::map<std::string, std::vector<uint8_t>>& state,
                 int carCount) {
    for (int car = 0; car < carCount; ++car) {
        const size_t at = static_cast<size_t>(car) * 12;
        float pos[3] = {}, vel[3] = {}, ang[3] = {};
        float fwd[3] = {}, right[3] = {}, up[3] = {};
        if (!readFloatArray(state, "car_states.pos_bt", at, pos) ||
            !readFloatArray(state, "car_states.vel_bt", at, vel) ||
            !readFloatArray(state, "car_states.internal_ang_vel", at, ang) ||
            !readFloatArray(state, "car_states.basis_forward", at, fwd) ||
            !readFloatArray(state, "car_states.basis_right", at, right) ||
            !readFloatArray(state, "car_states.basis_up", at, up)) {
            throw std::runtime_error("missing car full-state body field");
        }
        for (float value : pos) w.f32(value);
        for (float value : vel) w.f32(value);
        for (float value : ang) w.f32(value);
        for (float value : fwd) w.f32(value);
        for (float value : right) w.f32(value);
        for (float value : up) w.f32(value);
    }
    float pos[3] = {}, vel[3] = {}, ang[3] = {};
    float fwd[3] = {}, right[3] = {}, up[3] = {};
    if (!readFloatArray(state, "ball_states.pos_bt", 0, pos) ||
        !readFloatArray(state, "ball_states.vel_bt", 0, vel) ||
        !readFloatArray(state, "ball_states.ang_vel", 0, ang) ||
        !readFloatArray(state, "ball_states.basis_forward", 0, fwd) ||
        !readFloatArray(state, "ball_states.basis_right", 0, right) ||
        !readFloatArray(state, "ball_states.basis_up", 0, up)) {
        throw std::runtime_error("missing ball full-state body field");
    }
    for (float value : pos) w.f32(value);
    for (float value : vel) w.f32(value);
    for (float value : ang) w.f32(value);
    for (float value : fwd) w.f32(value);
    for (float value : right) w.f32(value);
    for (float value : up) w.f32(value);
}

void putUnsignedLE(std::vector<uint8_t>& out, size_t offset, size_t width, uint32_t value) {
    for (size_t i = 0; i < width; ++i) {
        out[offset + i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFFu);
    }
}

void setDriving(Arena* arena, const std::vector<int>& drv) {
    auto state = arena->GetFullState({"car_states", "ball_states"});
    auto dd_it = state.find("car_states.driving_disabled");
    if (dd_it == state.end() || state.find("car_states.boost") == state.end() ||
        state.find("ball_states.constrained_2d") == state.end()) {
        throw std::runtime_error("missing driving/constrained field in full state");
    }
    const size_t carSlots = state["car_states.boost"].size() / 4;
    const size_t ddWidth = carSlots ? dd_it->second.size() / carSlots : 0;
    if (!ddWidth || ddWidth > 4) throw std::runtime_error("unexpected driving_disabled width");
    for (size_t slot = 0; slot < drv.size() && slot < carSlots; ++slot) {
        putUnsignedLE(dd_it->second, slot * ddWidth, ddWidth, drv[slot] ? 0u : 1u);
    }
    auto c2_it = state.find("ball_states.constrained_2d");
    const size_t c2Width = c2_it->second.size();
    if (!c2Width || c2Width > 4) throw std::runtime_error("unexpected constrained_2d width");
    bool anyDriving = false;
    for (int d : drv) if (d) anyDriving = true;
    putUnsignedLE(c2_it->second, 0, c2Width, anyDriving ? 0u : 1u);
    std::map<std::string, std::vector<uint8_t>> patch;
    patch["car_states.driving_disabled"] = dd_it->second;
    patch["ball_states.constrained_2d"] = c2_it->second;
    arena->SetFullState(patch);
}

void creditBoost(Arena* arena, const std::vector<std::pair<int32_t, float>>& credits) {
    if (credits.empty()) return;
    auto state = arena->GetFullState({"car_states", "ball_states"});
    auto boost_it = state.find("car_states.boost");
    auto demo_it = state.find("car_states.is_demoed");
    if (boost_it == state.end() || demo_it == state.end()) {
        throw std::runtime_error("missing boost/demo field in full state");
    }
    const size_t slots = boost_it->second.size() / 4;
    const size_t demoWidth = slots ? demo_it->second.size() / slots : 0;
    if (!slots || !demoWidth) throw std::runtime_error("unexpected boost state size");
    std::vector<size_t> live;
    for (size_t j = 0; j < slots; ++j) {
        bool demoed = false;
        for (size_t w = 0; w < demoWidth; ++w) {
            if (demo_it->second[j * demoWidth + w]) demoed = true;
        }
        if (!demoed) live.push_back(j);
    }
    for (const auto& [rawSlot, gain] : credits) {
        size_t slot = static_cast<size_t>(rawSlot);
        if (live.size() < slots && slot < live.size()) slot = live[slot];
        if (slot >= slots) continue;
        float current = 0.0f;
        std::memcpy(&current, boost_it->second.data() + slot * 4, 4);
        const int m = static_cast<int>(std::lround(gain / 0.12f));
        const bool small = m >= 1 && m <= 4 &&
            std::fabs(gain - 0.12f * static_cast<float>(m)) < 1e-3f;
        const float next = small ? std::min(100.0f, current + 12.0f * static_cast<float>(m)) : 100.0f;
        std::memcpy(boost_it->second.data() + slot * 4, &next, 4);
    }
    std::map<std::string, std::vector<uint8_t>> patch;
    patch["car_states.boost"] = boost_it->second;
    arena->SetFullState(patch);
}

void setMutatorField(MutatorConfig& m, const std::string& n, double v) {
    const float f = static_cast<float>(v);
    const uint8_t b = v != 0.0 ? 1 : 0;
    if (n == "gravity_z") m.gravity_z = f;
    else if (n == "ball_radius") m.ball_radius = f;
    else if (n == "ball_mass") m.ball_mass = f;
    else if (n == "car_mass") m.car_mass = f;
    else if (n == "ball_drag") m.ball_drag = f;
    else if (n == "ball_friction") m.ball_friction = f;
    else if (n == "ball_restitution") m.ball_restitution = f;
    else if (n == "ball_max_speed") m.ball_max_speed = f;
    else if (n == "ball_max_ang_speed") m.ball_max_ang_speed = f;
    else if (n == "car_max_speed") m.car_max_speed = f;
    else if (n == "car_max_ang_speed") m.car_max_ang_speed = f;
    else if (n == "car_air_throttle_accel") m.car_air_throttle_accel = f;
    else if (n == "boost_max") m.boost_max = f;
    else if (n == "boost_used_per_second") m.boost_used_per_second = f;
    else if (n == "boost_min_time") m.boost_min_time = f;
    else if (n == "boost_accel_ground") m.boost_accel_ground = f;
    else if (n == "boost_accel_air") m.boost_accel_air = f;
    else if (n == "boost_spawn_amount") m.boost_spawn_amount = f;
    else if (n == "recharge_boost_per_second") m.recharge_boost_per_second = f;
    else if (n == "recharge_boost_delay") m.recharge_boost_delay = f;
    else if (n == "recharge_boost_enabled") m.recharge_boost_enabled = b;
    else if (n == "jump_accel") m.jump_accel = f;
    else if (n == "jump_immediate_speed") m.jump_immediate_speed = f;
    else if (n == "jump_min_time") m.jump_min_time = f;
    else if (n == "jump_reset_time_pad") m.jump_reset_time_pad = f;
    else if (n == "jump_max_time") m.jump_max_time = f;
    else if (n == "doublejump_max_delay") m.doublejump_max_delay = f;
    else if (n == "flip_torque_time") m.flip_torque_time = f;
    else if (n == "flip_torque_min_time") m.flip_torque_min_time = f;
    else if (n == "flip_pitchlock_time") m.flip_pitchlock_time = f;
    else if (n == "flip_pitchlock_extra_time") m.flip_pitchlock_extra_time = f;
    else if (n == "flip_initial_vel_scale") m.flip_initial_vel_scale = f;
    else if (n == "flip_torque_x") m.flip_torque_x = f;
    else if (n == "flip_torque_y") m.flip_torque_y = f;
    else if (n == "flip_forward_impulse_max_speed_scale") m.flip_forward_impulse_max_speed_scale = f;
    else if (n == "flip_side_impulse_max_speed_scale") m.flip_side_impulse_max_speed_scale = f;
    else if (n == "flip_backward_impulse_max_speed_scale") m.flip_backward_impulse_max_speed_scale = f;
    else if (n == "flip_backward_impulse_scale_x") m.flip_backward_impulse_scale_x = f;
    else if (n == "unlimited_flips") m.unlimited_flips = b;
    else if (n == "unlimited_double_jumps") m.unlimited_double_jumps = b;
    else if (n == "enable_team_demos") m.enable_team_demos = b;
    else if (n == "supersonic_start_speed") m.supersonic_start_speed = f;
    else if (n == "supersonic_maintain_min_speed") m.supersonic_maintain_min_speed = f;
    else if (n == "supersonic_maintain_max_time") m.supersonic_maintain_max_time = f;
    else if (n == "powerslide_rise_rate") m.powerslide_rise_rate = f;
    else if (n == "powerslide_fall_rate") m.powerslide_fall_rate = f;
    else if (n == "arena_friction") m.arena_friction = f;
    else if (n == "arena_restitution") m.arena_restitution = f;
    else if (n == "sticky_force") m.sticky_force = f;
    else if (n == "ball_car_extra_impulse_z_scale") m.ball_car_extra_impulse_z_scale = f;
    else if (n == "ball_car_extra_impulse_forward_scale") m.ball_car_extra_impulse_forward_scale = f;
    else if (n == "ball_car_extra_impulse_max_delta_vel") m.ball_car_extra_impulse_max_delta_vel = f;
    else if (n == "ball_hit_extra_force_scale") m.ball_hit_extra_force_scale = f;
    else if (n == "bump_force_scale") m.bump_force_scale = f;
    else if (n == "goal_base_threshold_y") m.goal_base_threshold_y = f;
    else if (n == "bump_cooldown_time") m.bump_cooldown_time = f;
    else if (n == "bump_min_forward_dist") m.bump_min_forward_dist = f;
    else if (n == "demo_respawn_time") m.demo_respawn_time = f;
    else if (n == "boost_pad_cooldown_small") m.boost_pad_cooldown_small = f;
    else if (n == "boost_pad_cooldown_big") m.boost_pad_cooldown_big = f;
    else if (n == "boost_pad_frame_frac") m.boost_pad_frame_frac = f;
    else if (n == "countdown_on_frame_start") m.countdown_on_frame_start = b != 0;
    else if (n == "frame_start_dt") m.frame_start_dt = f;
    else if (n == "car_air_control_pitch") m.car_air_control_pitch = f;
    else if (n == "car_air_control_yaw") m.car_air_control_yaw = f;
    else if (n == "car_air_control_roll") m.car_air_control_roll = f;
    else if (n == "car_air_damp_pitch") m.car_air_damp_pitch = f;
    else if (n == "car_air_damp_yaw") m.car_air_damp_yaw = f;
    else if (n == "car_air_damp_roll") m.car_air_damp_roll = f;
    else if (n == "kickoff_settled") m.kickoff_settled = b;
    else throw std::runtime_error("unknown mutator field: " + n);
}

} // namespace

int main() {
#if defined(_WIN32)
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    try {
        Reader r{std::cin};
        if (!r.ok)
            return 2;
        const int32_t nCars = r.i32();
        const int32_t nTicks = r.i32();
        if (!r.ok || nCars <= 0 || nCars > 8 || nTicks <= 0 || nTicks > 10000)
            return 3;
        std::vector<CarInput> cars(static_cast<size_t>(nCars));
        for (CarInput& car : cars) {
            car.team = static_cast<uint32_t>(r.i32());
            car.config = readConfig(r);
        }
        const int32_t fieldCount = r.i32();
        if (!r.ok || fieldCount < 0 || fieldCount > 10000)
            return 4;
        std::map<std::string, std::vector<uint8_t>> fullState;
        for (int32_t i = 0; i < fieldCount; ++i) {
            std::string name = r.str();
            const uint64_t size = r.u64();
            if (!r.ok || size > (1ull << 26))
                return 5;
            std::vector<uint8_t> value(static_cast<size_t>(size));
            if (size) r.bytes(value.data(), static_cast<size_t>(size));
            fullState.emplace(std::move(name), std::move(value));
        }

        const int32_t mutatorCount = r.i32();
        if (!r.ok || mutatorCount < 0 || mutatorCount > 256)
            return 11;
        std::vector<std::pair<std::string, double>> mutatorFields;
        for (int32_t i = 0; i < mutatorCount; ++i) {
            std::string name = r.str();
            const double value = r.f64();
            if (!r.ok)
                return 12;
            mutatorFields.emplace_back(std::move(name), value);
        }

        struct CallData {
            std::string name;
            std::vector<uint32_t> ids;
            bool game_order = false;
            std::vector<BoostPadState> pads;
            uint32_t car_id = 0;
            int value = 0;
        };
        const int32_t callCount = r.i32();
        if (!r.ok || callCount < 0 || callCount > 256)
            return 13;
        std::vector<CallData> calls;
        for (int32_t i = 0; i < callCount; ++i) {
            CallData call;
            call.name = r.str();
            if (call.name == "set_car_visit_order") {
                const int32_t n = r.i32();
                if (n < 0 || n > 8) return 14;
                for (int32_t k = 0; k < n; ++k) call.ids.push_back(static_cast<uint32_t>(r.i32()));
                call.game_order = r.u8() != 0;
            } else if (call.name == "set_boost_pad_states") {
                const int32_t n = r.i32();
                if (n < 0 || n > 48) return 15;
                call.pads.resize(static_cast<size_t>(n));
                for (int32_t k = 0; k < n; ++k) {
                    BoostPadState& p = call.pads[static_cast<size_t>(k)];
                    p.cooldown = r.f32();
                    p.is_active = r.u8();
                    p.is_big = r.u8();
                    p.pickup_frac_q = r.u16();
                    p.prev_locked_car_id = static_cast<uint32_t>(r.i32());
                    p.cur_locked_car_id = static_cast<uint32_t>(r.i32());
                }
            } else if (call.name == "set_respawn_slot_override" ||
                       call.name == "set_kickoff_spawn_override") {
                call.car_id = static_cast<uint32_t>(r.i32());
                call.value = r.i32();
            } else {
                throw std::runtime_error("unknown recording call: " + call.name);
            }
            if (!r.ok)
                return 16;
            calls.push_back(std::move(call));
        }

        const uint8_t timerHold = r.u8();
        if (!r.ok) return 17;

        ArenaConfig arenaConfig;
        arenaConfig.noBallRot = false;
        std::unique_ptr<Arena> arena(Arena::Create(GameMode::SOCCAR, arenaConfig, 120.0f));
        if (!arena)
            return 6;
        for (const CarInput& car : cars) {
            if (!arena->AddCar(car.team == 0 ? Team::Blue : Team::Orange, car.config))
                return 7;
        }
        MutatorConfig mutator{};
        arena->SetMutatorConfig(mutator);
        for (const auto& [name, value] : mutatorFields) {
            setMutatorField(mutator, name, value);
        }
        arena->SetMutatorConfig(mutator);
        for (const CallData& call : calls) {
            if (call.name == "set_car_visit_order") {
                arena->SetCarVisitOrder(call.ids, call.game_order);
            } else if (call.name == "set_boost_pad_states") {
                arena->SetBoostPadStates(call.pads);
            } else if (call.name == "set_respawn_slot_override") {
                arena->SetRespawnSlotOverride(call.car_id, call.value);
            } else if (call.name == "set_kickoff_spawn_override") {
                arena->SetKickoffSpawnOverride(call.car_id, call.value);
            }
        }
        arena->SetFullState(fullState);

        Writer w{std::cout};
        const bool diagnostics = []() {
            const char* v = std::getenv("ROCKETGPU_WORKER_DIAGNOSTICS");
            return v != nullptr && v[0] == '1';
        }();
        auto emit = [&]() {
            const auto state = arena->GetFullState({"car_states", "ball_states"});
            writeBodies(w, state, nCars);
            if (diagnostics) {
                const auto contacts = state.find("car_states.wheels_with_contact");
                const auto onGround = state.find("car_states.is_on_ground");
                const auto boost = state.find("car_states.boost");
                if (contacts == state.end() || onGround == state.end() || boost == state.end())
                    throw std::runtime_error("missing wheel diagnostics fields");
                const size_t slots = boost->second.size() / 4;
                const size_t contactStride = slots ? contacts->second.size() / slots : 0;
                const size_t groundStride = slots ? onGround->second.size() / slots : 0;
                if (contactStride < 4 || groundStride < 1)
                    throw std::runtime_error("unexpected wheel diagnostics sizes");
                for (int car = 0; car < nCars; ++car) {
                    const size_t cOff = static_cast<size_t>(car) * contactStride;
                    for (int wheel = 0; wheel < 4; ++wheel) {
                        const uint8_t v = contacts->second[cOff + static_cast<size_t>(wheel)] ? 1 : 0;
                        w.bytes(&v, 1);
                    }
                    const uint8_t og = onGround->second[static_cast<size_t>(car) * groundStride] ? 1 : 0;
                    w.bytes(&og, 1);
                }
            }
        };
        emit(); // tick 0, raw restored internal state

        for (int32_t tick = 0; tick < nTicks; ++tick) {
            std::vector<int> driving(static_cast<size_t>(nCars), 0);
            for (int32_t car = 0; car < nCars; ++car) {
                CarControls controls;
                controls.throttle = r.f32();
                controls.steer = r.f32();
                controls.pitch = r.f32();
                controls.yaw = r.f32();
                controls.roll = r.f32();
                controls.jump = r.u8() != 0;
                controls.boost = r.u8() != 0;
                controls.handbrake = r.u8() != 0;
                driving[static_cast<size_t>(car)] = r.u8() != 0 ? 1 : 0;
                Car* target = arena->GetCars()[static_cast<size_t>(car)];
                if (!target)
                    return 8;
                target->SetControls(controls);
            }
            const int32_t creditCount = r.i32();
            if (!r.ok || creditCount < 0 || creditCount > 64) return 18;
            std::vector<std::pair<int32_t, float>> credits;
            for (int32_t c = 0; c < creditCount; ++c) {
                const int32_t slot = r.i32();
                const float gain = r.f32();
                credits.emplace_back(slot, gain);
            }
            const float frac = r.f32();
            const float startDt = r.f32();
            if (!r.ok)
                return 9;
            if (!timerHold) {
                setDriving(arena.get(), driving);
            }
            mutator.boost_pad_frame_frac = std::isnan(frac)
                ? mutator.boost_pad_frame_frac : frac;
            mutator.frame_start_dt = startDt;
            arena->SetMutatorConfig(mutator);
            arena->Step(1);
            creditBoost(arena.get(), credits);
            emit();
        }
        std::cout.flush();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "rocketgpu worker: " << e.what() << "\n";
        return 10;
    }
}
