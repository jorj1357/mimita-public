#include "rl_physics/rl_rocketgpu_simulation.h"
#include "rl_physics/rl_simulation_internal.h"
#include "perf/vehicle-ai-tick-profiler.h"

#include <rocketgpu/rocketsim_compat.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#ifndef MIMITA_ROCKETGPU_REVISION
#define MIMITA_ROCKETGPU_REVISION "506bb8ab02909beedaab4cf6e510e1b59254e197"
#endif
#ifndef MIMITA_ROCKETGPU_CACHE_KEY
#define MIMITA_ROCKETGPU_CACHE_KEY "unknown"
#endif
#ifndef MIMITA_ROCKETGPU_LIBRARY_SHA256
#define MIMITA_ROCKETGPU_LIBRARY_SHA256 "unknown"
#endif

namespace rl_physics {
namespace {

using rocketgpu::CarConfig;
using rocketgpu::CarControls;
using rocketgpu::Team;
using rocketgpu::OctaneConfig;
using rocketgpu::compat::Arena;
using rocketgpu::compat::Car;
using rocketgpu::compat::ArenaConfig;
using rocketgpu::compat::BallStateCompat;
using rocketgpu::compat::CarStateCompat;
using rocketgpu::compat::GameMode;
using rocketgpu::compat::RotMat;

// Compat CarState/BallState expose Unreal units (UU): 100 UU per physical
// metre. Internal GPU BT fields are UU/50, but the public compat API converts
// to UU, so MiMITA metres map to UU with *100.
constexpr float kBulletUnitsPerMeter = 100.0f;
constexpr uint32_t kCheckpointSchemaVersion = 1;
constexpr int kExpectedSlots = 16;

struct Matrix3 {
    // Columns: forward, right, up (matching RotMat and rl_physics::Mat3).
    float c[3][3] = {{1.0f, 0.0f, 0.0f},
                     {0.0f, 1.0f, 0.0f},
                     {0.0f, 0.0f, 1.0f}};
};

// RocketGPU world is a right-handed Bullet frame with X width, Y length,
// Z up in 50-UU units (2 units per physical metre). MiMITA is right-handed
// with X along the arena length and Y across the width. K = +90 deg about Z:
// MiMITA (x,y,z) -> RocketGPU (-y,x,z), a proper rotation.
Vec3 coreVectorToMimita(const rocketgpu::Vec3& v) {
    return Vec3{v.y / kBulletUnitsPerMeter,
                -v.x / kBulletUnitsPerMeter,
                v.z / kBulletUnitsPerMeter};
}

rocketgpu::Vec3 mimitaVectorToCore(const Vec3& v) {
    return rocketgpu::Vec3{-v.y * kBulletUnitsPerMeter,
                           v.x * kBulletUnitsPerMeter,
                           v.z * kBulletUnitsPerMeter};
}

Vec3 coreAngularToMimita(const rocketgpu::Vec3& v) {
    // Axial vectors rotate the same way under proper rotation K^-1.
    return Vec3{v.y, -v.x, v.z};
}

rocketgpu::Vec3 mimitaAngularToCore(const Vec3& v) {
    return rocketgpu::Vec3{-v.y, v.x, v.z};
}

Matrix3 rotateBasisToCore(Matrix3 m) {
    for (int col = 0; col < 3; ++col) {
        const float x = m.c[col][0];
        const float y = m.c[col][1];
        m.c[col][0] = -y;
        m.c[col][1] = x;
    }
    return m;
}

Matrix3 rotateBasisToMimita(Matrix3 m) {
    for (int col = 0; col < 3; ++col) {
        const float x = m.c[col][0];
        const float y = m.c[col][1];
        m.c[col][0] = y;
        m.c[col][1] = -x;
    }
    return m;
}

Matrix3 matrixFromQuat(const Quat& q) {
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;
    Matrix3 m;
    m.c[0][0] = 1.0f - 2.0f * (yy + zz);
    m.c[0][1] = 2.0f * (xy + wz);
    m.c[0][2] = 2.0f * (xz - wy);
    m.c[1][0] = 2.0f * (xy - wz);
    m.c[1][1] = 1.0f - 2.0f * (xx + zz);
    m.c[1][2] = 2.0f * (yz + wx);
    m.c[2][0] = 2.0f * (xz + wy);
    m.c[2][1] = 2.0f * (yz - wx);
    m.c[2][2] = 1.0f - 2.0f * (xx + yy);
    return m;
}

Quat quatFromMatrix(const Matrix3& m) {
    // m.c is column-major; convert to the standard row-major entries.
    const float m00 = m.c[0][0], m01 = m.c[1][0], m02 = m.c[2][0];
    const float m10 = m.c[0][1], m11 = m.c[1][1], m12 = m.c[2][1];
    const float m20 = m.c[0][2], m21 = m.c[1][2], m22 = m.c[2][2];
    Quat q;
    const float trace = m00 + m11 + m22;
    if (trace > 0.0f) {
        const float s = std::sqrt(trace + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q.w = (m21 - m12) / s;
        q.x = 0.25f * s;
        q.y = (m01 + m10) / s;
        q.z = (m02 + m20) / s;
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q.w = (m02 - m20) / s;
        q.x = (m01 + m10) / s;
        q.y = 0.25f * s;
        q.z = (m12 + m21) / s;
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q.w = (m10 - m01) / s;
        q.x = (m02 + m20) / s;
        q.y = (m12 + m21) / s;
        q.z = 0.25f * s;
    }
    const float length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (length > 1e-8f) {
        q.x /= length; q.y /= length; q.z /= length; q.w /= length;
    } else {
        q = Quat{};
    }
    return q;
}

RotMat rotMatFromQuat(const Quat& q) {
    const Matrix3 core = rotateBasisToCore(matrixFromQuat(q));
    RotMat out;
    out.forward = rocketgpu::Vec3{core.c[0][0], core.c[0][1], core.c[0][2]};
    out.right = rocketgpu::Vec3{core.c[1][0], core.c[1][1], core.c[1][2]};
    out.up = rocketgpu::Vec3{core.c[2][0], core.c[2][1], core.c[2][2]};
    return out;
}

Quat quatFromRotMat(const RotMat& r) {
    Matrix3 core;
    core.c[0][0] = r.forward.x; core.c[0][1] = r.forward.y; core.c[0][2] = r.forward.z;
    core.c[1][0] = r.right.x; core.c[1][1] = r.right.y; core.c[1][2] = r.right.z;
    core.c[2][0] = r.up.x; core.c[2][1] = r.up.y; core.c[2][2] = r.up.z;
    return quatFromMatrix(rotateBasisToMimita(core));
}

Quat nativeQuatFromRotMat(const RotMat& r) {
    Matrix3 core;
    core.c[0][0] = r.forward.x; core.c[0][1] = r.forward.y; core.c[0][2] = r.forward.z;
    core.c[1][0] = r.right.x; core.c[1][1] = r.right.y; core.c[1][2] = r.right.z;
    core.c[2][0] = r.up.x; core.c[2][1] = r.up.y; core.c[2][2] = r.up.z;
    return quatFromMatrix(core);
}

Vec3 coreDirectionToMimita(const rocketgpu::Vec3& v) {
    return Vec3{v.y, -v.x, v.z};
}

CarControls toCarControls(const Controls& controls) {
    CarControls out;
    out.throttle = std::clamp(controls.throttle, -1.0f, 1.0f);
    out.steer = std::clamp(controls.steer, -1.0f, 1.0f);
    out.pitch = std::clamp(controls.pitch, -1.0f, 1.0f);
    out.yaw = std::clamp(controls.yaw, -1.0f, 1.0f);
    out.roll = std::clamp(controls.roll, -1.0f, 1.0f);
    out.jump = controls.jump ? 1 : 0;
    out.boost = controls.boost ? 1 : 0;
    out.handbrake = controls.handbrake ? 1 : 0;
    return out;
}

Controls fromCarControls(const CarControls& controls) {
    Controls out;
    out.throttle = controls.throttle;
    out.steer = controls.steer;
    out.pitch = controls.pitch;
    out.yaw = controls.yaw;
    out.roll = controls.roll;
    out.jump = controls.jump != 0;
    out.boost = controls.boost != 0;
    out.handbrake = controls.handbrake != 0;
    return out;
}

// RocketGPU's CarStateCompat wheel order is internal (0/2 right, 1/3 left:
// [FR, FL, RR, RL]). MiMITA canonical order is [FL, FR, RL, RR]. This mapping
// is an involution, so it converts both directions.
constexpr int kCoreToCanonicalWheel[4] = {1, 0, 3, 2};

CarStateCompat toCoreCarState(const CarSnapshot& snapshot) {
    CarStateCompat out;
    out.pos = mimitaVectorToCore(snapshot.position);
    out.rotMat = rotMatFromQuat(snapshot.orientation);
    out.vel = mimitaVectorToCore(snapshot.velocity);
    out.angVel = mimitaAngularToCore(snapshot.angularVelocity);
    out.isOnGround = snapshot.onGround;
    for (int i = 0; i < 4; ++i)
        out.wheelsWithContact[i] =
            snapshot.wheelContact[kCoreToCanonicalWheel[i]];
    out.hasJumped = snapshot.hasJumped;
    out.hasDoubleJumped = snapshot.hasDoubleJumped;
    out.hasFlipped = snapshot.hasFlipped;
    out.flipRelTorque = mimitaAngularToCore(snapshot.flipRelTorque);
    out.jumpTime = snapshot.jumpTime;
    out.flipTime = snapshot.flipTime;
    out.isFlipping = snapshot.isFlipping;
    out.isJumping = snapshot.isJumping;
    out.airTime = snapshot.airTime;
    out.airTimeSinceJump = snapshot.airTimeSinceJump;
    out.boost = snapshot.boost;
    out.handbrakeVal = snapshot.handbrake;
    out.isBoosting = snapshot.isBoosting;
    out.isSupersonic = snapshot.isSupersonic;
    out.isAutoFlipping = snapshot.isAutoFlipping;
    out.autoFlipTimer = snapshot.autoFlipTimer;
    out.autoFlipTorqueScale = snapshot.autoFlipTorqueScale;
    out.lastControls = toCarControls(snapshot.lastControls);
    return out;
}

CarSnapshot fromCoreCarState(const CarStateCompat& state,
                             uint32_t carId,
                             uint32_t entityId) {
    CarSnapshot out;
    out.carId = carId;
    out.entityId = entityId;
    out.position = coreVectorToMimita(state.pos);
    out.orientation = quatFromRotMat(state.rotMat);
    out.velocity = coreVectorToMimita(state.vel);
    out.angularVelocity = coreAngularToMimita(state.angVel);
    out.nativePosition = Vec3{state.pos.x, state.pos.y, state.pos.z};
    out.nativeOrientation = nativeQuatFromRotMat(state.rotMat);
    out.nativeVelocity = Vec3{state.vel.x, state.vel.y, state.vel.z};
    out.onGround = state.isOnGround;
    for (int i = 0; i < 4; ++i)
        out.wheelContact[i] =
            state.wheelsWithContact[kCoreToCanonicalWheel[i]];
    out.dodgeAvailable = state.isOnGround ||
        (!state.hasFlipped && !state.hasDoubleJumped &&
         state.airTimeSinceJump < 1.25f);
    out.hasJumped = state.hasJumped;
    out.hasDoubleJumped = state.hasDoubleJumped;
    out.hasFlipped = state.hasFlipped;
    out.isFlipping = state.isFlipping;
    out.isJumping = state.isJumping;
    out.isBoosting = state.isBoosting;
    out.isSupersonic = state.isSupersonic;
    out.isAutoFlipping = state.isAutoFlipping;
    out.boost = state.boost;
    out.handbrake = state.handbrakeVal;
    out.jumpTime = state.jumpTime;
    out.flipTime = state.flipTime;
    out.airTime = state.airTime;
    out.airTimeSinceJump = state.airTimeSinceJump;
    out.autoFlipTimer = state.autoFlipTimer;
    out.autoFlipTorqueScale = state.autoFlipTorqueScale;
    out.flipRelTorque = coreAngularToMimita(state.flipRelTorque);
    out.lastControls = fromCarControls(state.lastControls);
    return out;
}

BallStateCompat toCoreBallState(const BallSnapshot& snapshot) {
    BallStateCompat out;
    out.pos = mimitaVectorToCore(snapshot.position);
    out.rotMat = rotMatFromQuat(snapshot.orientation);
    out.vel = mimitaVectorToCore(snapshot.velocity);
    out.angVel = mimitaAngularToCore(snapshot.angularVelocity);
    return out;
}

BallSnapshot fromCoreBallState(const BallStateCompat& state, uint32_t entityId) {
    BallSnapshot out;
    out.entityId = entityId;
    out.position = coreVectorToMimita(state.pos);
    out.orientation = quatFromRotMat(state.rotMat);
    out.velocity = coreVectorToMimita(state.vel);
    out.angularVelocity = coreAngularToMimita(state.angVel);
    out.sleeping = false;
    return out;
}

// Compact SHA-256 used only to verify the runtime arena manifest.
constexpr uint32_t kShaRound[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

uint32_t rotr(uint32_t value, uint32_t count) {
    return (value >> count) | (value << (32u - count));
}

void shaTransform(std::array<uint32_t, 8>& state, const uint8_t* block) {
    uint32_t w[64] = {};
    for (int i = 0; i < 16; ++i) {
        w[i] = (uint32_t(block[i * 4]) << 24) |
               (uint32_t(block[i * 4 + 1]) << 16) |
               (uint32_t(block[i * 4 + 2]) << 8) |
               uint32_t(block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^
                            (w[i - 15] >> 3);
        const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^
                            (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; ++i) {
        const uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        const uint32_t ch = (e & f) ^ ((~e) & g);
        const uint32_t temp1 = h + s1 + ch + kShaRound[i] + w[i];
        const uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const uint32_t temp2 = s0 + maj;
        h = g; g = f; f = e; e = d + temp1;
        d = c; c = b; b = a; a = temp1 + temp2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

std::string sha256Bytes(const std::string& bytes) {
    std::array<uint32_t, 8> state = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
    };
    const uint8_t* input = reinterpret_cast<const uint8_t*>(bytes.data());
    size_t offset = 0;
    while (offset + 64 <= bytes.size()) {
        shaTransform(state, input + offset);
        offset += 64;
    }
    uint8_t tail[128] = {};
    const size_t remaining = bytes.size() - offset;
    if (remaining) std::memcpy(tail, input + offset, remaining);
    tail[remaining] = 0x80;
    const size_t blocks = (remaining + 1 + 8 + 63) / 64;
    const uint64_t bits = uint64_t(bytes.size()) * 8u;
    for (int i = 0; i < 8; ++i)
        tail[blocks * 64 - 1 - i] = uint8_t(bits >> (i * 8));
    for (size_t block = 0; block < blocks; ++block)
        shaTransform(state, tail + block * 64);
    static const char* digits = "0123456789abcdef";
    std::string out(64, '0');
    for (int i = 0; i < 8; ++i) {
        for (int b = 0; b < 4; ++b) {
            const uint8_t value = uint8_t(state[i] >> (24 - b * 8));
            out[(i * 4 + b) * 2] = digits[value >> 4];
            out[(i * 4 + b) * 2 + 1] = digits[value & 0xf];
        }
    }
    return out;
}

bool sha256File(const std::filesystem::path& path, std::string& out,
                std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        error = "cannot open arena mesh file: " + path.string();
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (!file.good() && !file.eof()) {
        error = "cannot read arena mesh file: " + path.string();
        return false;
    }
    out = sha256Bytes(buffer.str());
    return true;
}

struct ArenaManifest {
    std::filesystem::path root;
    std::string manifestPath;
    std::string referenceManifestSha;
    uint64_t totalTriangles = 0;
    int slotCount = 0;
};

bool loadArenaManifest(const std::filesystem::path& root,
                       ArenaManifest& out, std::string& error) {
    const auto manifestPath = root / "manifest.json";
    std::ifstream file(manifestPath, std::ios::binary);
    if (!file.is_open()) {
        error = "RocketGPU arena manifest missing: " + manifestPath.string();
        return false;
    }
    nlohmann::json manifest;
    try {
        file >> manifest;
    } catch (const std::exception& e) {
        error = std::string("RocketGPU arena manifest parse failed: ") + e.what();
        return false;
    }
    if (!manifest.is_object() ||
        manifest.value("schema", std::string()) != "mimita.rocketgpu.arena.v1") {
        error = "RocketGPU arena manifest schema mismatch: " +
                manifestPath.string();
        return false;
    }
    const std::string revision = manifest.value("revision", std::string());
    if (revision != MIMITA_ROCKETGPU_REVISION) {
        error = "RocketGPU arena manifest revision mismatch: " + revision;
        return false;
    }
    if (!manifest.contains("slots") || !manifest["slots"].is_array() ||
        manifest["slots"].size() != kExpectedSlots) {
        error = "RocketGPU arena manifest must list exactly 16 collision slots";
        return false;
    }
    std::array<bool, kExpectedSlots> seen{};
    for (const auto& slot : manifest["slots"]) {
        if (!slot.is_object()) {
            error = "RocketGPU arena manifest slot entry is not an object";
            return false;
        }
        const int index = slot.value("slot", -1);
        const std::string rel = slot.value("file", std::string());
        const std::string expected = slot.value("sha256", std::string());
        if (index < 0 || index >= kExpectedSlots || seen[index]) {
            error = "RocketGPU arena manifest has invalid or duplicate slot";
            return false;
        }
        if (rel.empty() || expected.size() != 64) {
            error = "RocketGPU arena manifest slot has incomplete file/hash";
            return false;
        }
        const auto filePath = root / rel;
        std::string actual;
        if (!sha256File(filePath, actual, error)) return false;
        if (actual != expected) {
            error = "RocketGPU arena mesh hash mismatch for slot " +
                    std::to_string(index) + ": " + filePath.string();
            return false;
        }
        seen[index] = true;
    }
    for (bool value : seen) {
        if (!value) {
            error = "RocketGPU arena manifest is missing a slot";
            return false;
        }
    }
    out.root = std::filesystem::absolute(root);
    out.manifestPath = std::filesystem::absolute(manifestPath).string();
    out.referenceManifestSha =
        manifest.value("reference_manifest_sha256", std::string());
    if (out.referenceManifestSha.empty()) {
        error = "RocketGPU arena manifest lacks reference manifest identity";
        return false;
    }
    out.totalTriangles = manifest.value("total_triangles", uint64_t(0));
    out.slotCount = static_cast<int>(manifest["slots"].size());
    return true;
}

bool resolveArenaRoot(const RocketGpuSimulationOptions& options,
                      ArenaManifest& manifest, std::string& error) {
    // An explicit request (caller option or environment override) is
    // authoritative and fails closed; never silently fall through to another
    // arena root when the requested reference package is missing/corrupt.
    std::vector<std::filesystem::path> candidates;
    if (!options.arenaRoot.empty()) {
        candidates.emplace_back(options.arenaRoot);
    } else {
        for (const char* name : {"MIMITA_ROCKETGPU_ARENA_DIR",
                                 "ROCKETGPU_COLLISION_MESH_DIR"}) {
            if (const char* value = std::getenv(name)) {
                if (*value) {
                    candidates.emplace_back(value);
                    break;
                }
            }
        }
        if (candidates.empty()) {
            std::error_code ec;
            const auto cwd = std::filesystem::current_path(ec);
            if (!ec) {
                candidates.push_back(cwd / "assets" / "maps" / "rl" / "rocketgpu");
                candidates.push_back(cwd / ".." / "assets" / "maps" / "rl" / "rocketgpu");
                candidates.push_back(cwd / ".." / ".." / "assets" / "maps" / "rl" / "rocketgpu");
            }
        }
    }
    std::string lastError = "RocketGPU arena root not found";
    for (const auto& candidate : candidates) {
        std::error_code existsError;
        if (!std::filesystem::exists(candidate / "manifest.json", existsError)) {
            lastError = "RocketGPU arena manifest missing under " +
                        candidate.string();
            continue;
        }
        ArenaManifest loaded;
        std::string candidateError;
        if (loadArenaManifest(candidate, loaded, candidateError)) {
            manifest = loaded;
            return true;
        }
        lastError = candidateError;
    }
    error = lastError;
    return false;
}

bool configureRocketGpuMeshRoot(const ArenaManifest& manifest,
                                std::string& error) {
#if defined(_WIN32)
    if (_putenv_s("ROCKETGPU_COLLISION_MESH_DIR",
                  manifest.root.string().c_str()) != 0) {
        error = "failed to set ROCKETGPU_COLLISION_MESH_DIR for RocketGPU arena";
        return false;
    }
#else
    if (setenv("ROCKETGPU_COLLISION_MESH_DIR",
               manifest.root.string().c_str(), 1) != 0) {
        error = "failed to set ROCKETGPU_COLLISION_MESH_DIR for RocketGPU arena";
        return false;
    }
#endif
    return true;
}

std::string architectureName() {
    return sizeof(void*) == 8 ? "x64" : "x86";
}

BackendIdentity makeIdentity(const ArenaManifest& manifest) {
    BackendIdentity identity;
    identity.backend = BackendKind::RocketGpu;
    identity.name = "rocketgpu";
    identity.engineVersion = "1.4.1";
    identity.revision = MIMITA_ROCKETGPU_REVISION;
    identity.librarySha256 = MIMITA_ROCKETGPU_LIBRARY_SHA256;
    identity.cacheKey = MIMITA_ROCKETGPU_CACHE_KEY;
    identity.tickRateHz = 120;
    identity.arenaManifestSha256 = manifest.referenceManifestSha;
    identity.geometryHash = manifest.referenceManifestSha;
    identity.geometryTriangles = manifest.totalTriangles;
    return identity;
}

bool sameBackendIdentity(const BackendIdentity& a, const BackendIdentity& b) {
    return a.backend == b.backend && a.name == b.name &&
           a.engineVersion == b.engineVersion && a.revision == b.revision &&
           a.librarySha256 == b.librarySha256 &&
           a.arenaManifestSha256 == b.arenaManifestSha256 &&
           a.tickRateHz == b.tickRateHz;
}

struct CarBinding {
    uint32_t requestedId = 0;
    uint32_t entityId = 0;
    uint32_t arenaCarId = 0;
    bool orange = false;
};

constexpr uint32_t kNativeStateMagic = 0x4D494D47u; // "GMIM"
constexpr uint32_t kNativeStateFormatVersion = 1;

void appendU32(std::vector<uint8_t>& out, uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<uint8_t>(value >> (i * 8)));
}

void appendU64(std::vector<uint8_t>& out, uint64_t value) {
    for (int i = 0; i < 8; ++i)
        out.push_back(static_cast<uint8_t>(value >> (i * 8)));
}

bool readU32(const std::vector<uint8_t>& data, size_t& offset,
             uint32_t& value) {
    if (offset + 4 > data.size()) return false;
    value = 0;
    for (int i = 0; i < 4; ++i)
        value |= static_cast<uint32_t>(data[offset + i]) << (i * 8);
    offset += 4;
    return true;
}

bool readU64(const std::vector<uint8_t>& data, size_t& offset,
             uint64_t& value) {
    if (offset + 8 > data.size()) return false;
    value = 0;
    for (int i = 0; i < 8; ++i)
        value |= static_cast<uint64_t>(data[offset + i]) << (i * 8);
    offset += 8;
    return true;
}

bool captureNativeState(const Arena& arena, std::vector<uint8_t>& out,
                        std::string& error) {
    try {
        std::vector<uint8_t> wrapper;
        arena.Serialize(wrapper);
        const std::map<std::string, std::vector<uint8_t>> full =
            arena.GetFullState();
        out.clear();
        appendU32(out, kNativeStateMagic);
        appendU32(out, kNativeStateFormatVersion);
        appendU64(out, static_cast<uint64_t>(wrapper.size()));
        out.insert(out.end(), wrapper.begin(), wrapper.end());
        appendU32(out, static_cast<uint32_t>(full.size()));
        for (const auto& entry : full) {
            if (entry.first.size() > 0xFFFFFFFFu) {
                error = "RocketGPU native field name is too long";
                return false;
            }
            appendU32(out, static_cast<uint32_t>(entry.first.size()));
            out.insert(out.end(), entry.first.begin(), entry.first.end());
            appendU64(out, static_cast<uint64_t>(entry.second.size()));
            out.insert(out.end(), entry.second.begin(), entry.second.end());
        }
        return !out.empty();
    } catch (const std::exception& e) {
        error = std::string("RocketGPU native state save failed: ") + e.what();
        return false;
    }
}

bool restoreNativeState(const std::vector<uint8_t>& bytes,
                        std::unique_ptr<Arena>& out, std::string& error) {
    size_t offset = 0;
    uint32_t magic = 0, version = 0, fieldCount = 0;
    uint64_t wrapperSize = 0;
    if (!readU32(bytes, offset, magic) ||
        !readU32(bytes, offset, version) ||
        magic != kNativeStateMagic || version != kNativeStateFormatVersion) {
        error = "RocketGPU native checkpoint header/version mismatch";
        return false;
    }
    if (!readU64(bytes, offset, wrapperSize) ||
        wrapperSize > bytes.size() - offset) {
        error = "RocketGPU native checkpoint wrapper is truncated";
        return false;
    }
    std::vector<uint8_t> wrapper(bytes.begin() + offset,
                                 bytes.begin() + offset +
                                     static_cast<size_t>(wrapperSize));
    offset += static_cast<size_t>(wrapperSize);
    if (!readU32(bytes, offset, fieldCount) || fieldCount > 100000u) {
        error = "RocketGPU native checkpoint field table is invalid";
        return false;
    }
    std::map<std::string, std::vector<uint8_t>> fields;
    for (uint32_t i = 0; i < fieldCount; ++i) {
        uint32_t nameSize = 0;
        uint64_t valueSize = 0;
        if (!readU32(bytes, offset, nameSize) ||
            nameSize > bytes.size() - offset) {
            error = "RocketGPU native checkpoint field name is truncated";
            return false;
        }
        std::string name(reinterpret_cast<const char*>(bytes.data() + offset),
                         nameSize);
        offset += nameSize;
        if (!readU64(bytes, offset, valueSize) ||
            valueSize > bytes.size() - offset) {
            error = "RocketGPU native checkpoint field value is truncated";
            return false;
        }
        std::vector<uint8_t> value(
            bytes.begin() + offset,
            bytes.begin() + offset + static_cast<size_t>(valueSize));
        offset += static_cast<size_t>(valueSize);
        fields.emplace(std::move(name), std::move(value));
    }
    if (offset != bytes.size()) {
        error = "RocketGPU native checkpoint has trailing bytes";
        return false;
    }
    try {
        std::unique_ptr<Arena> arena(Arena::DeserializeNew(wrapper));
        if (!arena) {
            error = "RocketGPU native checkpoint wrapper decode returned null";
            return false;
        }
        arena->SetFullState(fields);
        out = std::move(arena);
        return true;
    } catch (const std::exception& e) {
        error = std::string("RocketGPU native checkpoint decode failed: ") +
                e.what();
        return false;
    }
}

NativeCarConfig effectiveNativeConfigFromCore(const CarConfig& cfg,
                                                bool overrideReference) {
    constexpr float kMetersPerUU = 0.01f;
    NativeCarConfig out{};
    out.overrideReference = overrideReference;
    out.hitboxSizeM = {cfg.hitbox_size.x * kMetersPerUU,
                       cfg.hitbox_size.y * kMetersPerUU,
                       cfg.hitbox_size.z * kMetersPerUU};
    out.hitboxOffsetM = {cfg.hitbox_offset.x * kMetersPerUU,
                         cfg.hitbox_offset.y * kMetersPerUU,
                         cfg.hitbox_offset.z * kMetersPerUU};
    out.frontWheelsOffsetM = {cfg.front_wheels_offset.x * kMetersPerUU,
                              cfg.front_wheels_offset.y * kMetersPerUU,
                              cfg.front_wheels_offset.z * kMetersPerUU};
    out.backWheelsOffsetM = {cfg.back_wheels_offset.x * kMetersPerUU,
                             cfg.back_wheels_offset.y * kMetersPerUU,
                             cfg.back_wheels_offset.z * kMetersPerUU};
    out.frontWheelRadiusM = cfg.front_wheel_radius * kMetersPerUU;
    out.backWheelRadiusM = cfg.back_wheel_radius * kMetersPerUU;
    out.frontSuspensionRestM =
        cfg.front_suspension_rest * kMetersPerUU;
    out.backSuspensionRestM = cfg.back_suspension_rest * kMetersPerUU;
    for (int i = 0; i < 6; ++i)
        out.steerAngleCurveDeg[i] = cfg.steer_angle_curve_deg[i];
    for (int i = 0; i < 2; ++i)
        out.powerslideSteerCurveDeg[i] =
            cfg.powerslide_steer_angle_curve_deg[i];
    out.dodgeDeadzone = cfg.dodge_deadzone;
    out.body = static_cast<int>(cfg.body);
    out.spawnZM = cfg.spawn_z * kMetersPerUU;
    out.threeWheels = cfg.three_wheels != 0;
    return out;
}

class RocketGpuSimulation final : public Simulation {
public:
    RocketGpuSimulation(ArenaManifest manifest, BackendIdentity identity,
                        bool bindAsActive, uint64_t initialStepOwner)
        : mManifest(std::move(manifest)), mIdentity(std::move(identity)),
          mBindAsActive(bindAsActive), mStepOwner(initialStepOwner) {}

    ~RocketGpuSimulation() override {
        if (mBindAsActive && activeRlSimulation() == this)
            detail::setActiveRlSimulation(nullptr);
    }

    bool initialize(const SimulationInitialState& initial, std::string& error) {
        if (initial.cars.empty()) {
            error = "RocketGPU simulation requires at least one car";
            return false;
        }
        if (!configureRocketGpuMeshRoot(mManifest, error))
            return false;
        std::unique_ptr<Arena> arena;
        if (!createArena(arena, error))
            return false;
        mCars.clear();
        mAppliedNativeConfigs.clear();
        for (const SimulationCarInit& carInit : initial.cars) {
            if (carInit.carId == 0) {
                error = "RocketGPU simulation car id must be nonzero";
                return false;
            }
            for (const CarBinding& existing : mCars) {
                if (existing.requestedId == carInit.carId) {
                    error = "RocketGPU simulation duplicate car id";
                    return false;
                }
            }
            CarConfig carConfig = OctaneConfig();
            const NativeCarConfig& native = carInit.nativeConfig;
            if (native.overrideReference) {
                // CarConfig is already in car-local forward/right/up axes.
                // Do not swap x/y here: hitbox size, hitbox offset, and wheel
                // offsets use the same frame as the solver's car basis.
                constexpr float kUU = 100.0f;
                carConfig.hitbox_size = {native.hitboxSizeM.x * kUU,
                                         native.hitboxSizeM.y * kUU,
                                         native.hitboxSizeM.z * kUU};
                carConfig.hitbox_offset = {native.hitboxOffsetM.x * kUU,
                                           native.hitboxOffsetM.y * kUU,
                                           native.hitboxOffsetM.z * kUU};
                carConfig.front_wheels_offset = {
                    native.frontWheelsOffsetM.x * kUU,
                    native.frontWheelsOffsetM.y * kUU,
                    native.frontWheelsOffsetM.z * kUU};
                carConfig.back_wheels_offset = {
                    native.backWheelsOffsetM.x * kUU,
                    native.backWheelsOffsetM.y * kUU,
                    native.backWheelsOffsetM.z * kUU};
                carConfig.front_wheel_radius = native.frontWheelRadiusM * kUU;
                carConfig.back_wheel_radius = native.backWheelRadiusM * kUU;
                carConfig.front_suspension_rest =
                    native.frontSuspensionRestM * kUU;
                carConfig.back_suspension_rest =
                    native.backSuspensionRestM * kUU;
                for (int i = 0; i < 6; ++i)
                    carConfig.steer_angle_curve_deg[i] =
                        native.steerAngleCurveDeg[i];
                for (int i = 0; i < 2; ++i)
                    carConfig.powerslide_steer_angle_curve_deg[i] =
                        native.powerslideSteerCurveDeg[i];
                carConfig.dodge_deadzone = native.dodgeDeadzone;
                carConfig.body = static_cast<uint16_t>(
                    std::max(0, native.body));
                carConfig.spawn_z = native.spawnZM * kUU;
                carConfig.three_wheels = native.threeWheels ? 1 : 0;
            }
            Car* car = arena->AddCar(carInit.orange ? Team::Orange : Team::Blue,
                                     carConfig);
            if (!car) {
                error = "RocketGPU AddCar returned null";
                return false;
            }
            mAppliedNativeConfigs.push_back(effectiveNativeConfigFromCore(
                carConfig, native.overrideReference));
            car->SetState(toCoreCarState(carInit.state));
            CarBinding binding;
            binding.requestedId = carInit.carId;
            binding.entityId = carInit.entityId;
            binding.arenaCarId = car->id;
            binding.orange = carInit.orange;
            mCars.push_back(binding);
        }
        if (!arena->ball) {
            error = "RocketGPU SOCCAR arena has no ball";
            return false;
        }
        arena->ball->SetState(toCoreBallState(initial.ball));
        mBallEntityId = initial.ball.entityId;
        std::vector<uint8_t> initialBytes;
        if (!captureNativeState(*arena, initialBytes, error))
            return false;
        mInitialState = std::move(initialBytes);
        mArena = std::move(arena);
        if (mBindAsActive)
            detail::setActiveRlSimulation(this);
        return true;
    }

    bool stepAs(uint64_t ownerId, std::string& error) override {
        if (ownerId == 0 || ownerId != mStepOwner) {
            error = "RocketGPU step owner mismatch";
            return false;
        }
        return step(error);
    }

    bool setStepOwner(uint64_t ownerId, std::string& error) override {
        mStepOwner = ownerId;
        error.clear();
        return true;
    }

    uint64_t stepOwner() const override { return mStepOwner; }

    bool step(std::string& error) override {
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        if (mStepOwner == 0) {
            error = "RocketGPU simulation has no step owner";
            return false;
        }
        if (std::fabs(mArena->GetTickRate() - 120.0f) > 1e-4f) {
            error = "RocketGPU arena is not running at 120 Hz";
            return false;
        }
        const uint64_t before = mArena->GetTickCount();
        try {
            {
            MimitaPerf::Scope solverScope(
                &MimitaPerf::counters().rocketArenaStepUs);
            mArena->Step(1);
            }
        } catch (const std::exception& e) {
            error = std::string("RocketGPU step failed: ") + e.what();
            return false;
        }
        if (mArena->GetTickCount() != before + 1) {
            error = "RocketGPU step did not advance exactly one tick";
            return false;
        }
        if (!mInfiniteBoostCars.empty())
        {
            MimitaPerf::Scope boostScope(
                &MimitaPerf::counters().rocketInfiniteBoostUs);
            if (!applyInfiniteBoost(error))
                return false;
        }
        return true;
    }

    StateSnapshot getState() const override {
        MimitaPerf::Scope stateScope(
            &MimitaPerf::counters().rocketGetStateUs);
        StateSnapshot snapshot;
        if (!mArena) return snapshot;
        const uint64_t currentTick = mArena->GetTickCount();
        snapshot.tick = currentTick;
        snapshot.tickRateHz = static_cast<uint32_t>(std::lround(mArena->GetTickRate()));
        snapshot.ball.entityId = mBallEntityId;
        if (mArena->ball) {
            snapshot.ball = fromCoreBallState(mArena->ball->GetState(),
                                              mBallEntityId);
        }
        snapshot.cars.reserve(mCars.size());
        // RocketGPU records a contact with the environment tick that was current
        // before StepEnv increments env.tick at the end of the step, while
        // Arena::tick_count_ is advanced by Arena::Step after sim_->step().
        // A contact produced by the just-completed step therefore carries
        // currentTick - 1, not snapshot.tick.
        const uint64_t stepTick =
            currentTick > 0 ? currentTick - 1 : ~0ULL;
        for (const CarBinding& binding : mCars) {
            Car* car = findCar(binding);
            if (!car) continue;
            const CarStateCompat coreState = car->GetState();
            CarSnapshot carSnapshot = fromCoreCarState(
                coreState, binding.requestedId, binding.entityId);
            carSnapshot.ballContact =
                coreState.ballHitInfo.isValid &&
                coreState.ballHitInfo.tickCountWhenHit == stepTick;
            carSnapshot.carContact = coreState.carContact.otherCarID != 0;
            carSnapshot.otherCarId = coreState.carContact.otherCarID;
            carSnapshot.contactNormal = coreDirectionToMimita(
                coreState.worldContact.contactNormal);
            if (coreState.latestTouch.tick != ~0ULL &&
                coreState.latestTouch.tick == stepTick) {
                carSnapshot.ballContact = true;
                carSnapshot.contactPosition = coreVectorToMimita(
                    coreState.latestTouch.location);
                carSnapshot.contactNormal = coreDirectionToMimita(
                    coreState.latestTouch.normal);
            }
            snapshot.cars.push_back(std::move(carSnapshot));
        }
        return snapshot;
    }

    bool setControls(uint32_t carId, const Controls& controls,
                     std::string& error) override {
        MimitaPerf::Scope controlsScope(
            &MimitaPerf::counters().rocketSetControlsUs);
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        for (const CarBinding& binding : mCars) {
            if (binding.requestedId != carId) continue;
            Car* car = findCar(binding);
            if (!car) {
                error = "RocketGPU car is missing from the arena";
                return false;
            }
            car->SetControls(toCarControls(controls));
            return true;
        }
        error = "RocketGPU unknown car id " + std::to_string(carId);
        return false;
    }

    bool setBallState(const Vec3& position, const Quat& orientation,
                      const Vec3& velocity, const Vec3& angularVelocity,
                      std::string& error) override {
        if (!mArena || !mArena->ball) {
            error = "RocketGPU arena has no ball";
            return false;
        }
        BallSnapshot snapshot;
        snapshot.position = position;
        snapshot.orientation = orientation;
        snapshot.velocity = velocity;
        snapshot.angularVelocity = angularVelocity;
        mArena->ball->SetState(toCoreBallState(snapshot));
        error.clear();
        return true;
    }

    bool setCarState(uint32_t carId, const Vec3& position,
                     const Quat& orientation, const Vec3& velocity,
                     const Vec3& angularVelocity, bool resetState,
                     std::string& error) override {
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        for (const CarBinding& binding : mCars) {
            if (binding.requestedId != carId) continue;
            Car* car = findCar(binding);
            if (!car) break;
            CarStateCompat state = car->GetState();
            state.pos = mimitaVectorToCore(position);
            state.rotMat = rotMatFromQuat(orientation);
            state.vel = mimitaVectorToCore(velocity);
            state.angVel = mimitaAngularToCore(angularVelocity);
            if (resetState) {
                state.hasJumped = false;
                state.hasDoubleJumped = false;
                state.hasFlipped = false;
                state.isFlipping = false;
                state.isJumping = false;
                state.isAutoFlipping = false;
                state.jumpTime = 0.0f;
                state.flipTime = 0.0f;
                state.airTime = 0.0f;
                state.airTimeSinceJump = 0.0f;
                state.autoFlipTimer = 0.0f;
                state.lastControls = CarControls{};
            }
            car->SetState(state);
            error.clear();
            return true;
        }
        error = "RocketGPU unknown car id " + std::to_string(carId);
        return false;
    }

    bool setInfiniteBoost(uint32_t carId, bool enabled,
                          std::string& error) override {
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        bool known = false;
        for (const CarBinding& binding : mCars) {
            if (binding.requestedId == carId) {
                known = true;
                break;
            }
        }
        if (!known) {
            error = "RocketGPU unknown car id " + std::to_string(carId);
            return false;
        }
        const bool wasEnabled = mInfiniteBoostCars.count(carId) != 0;
        if (enabled)
            mInfiniteBoostCars.insert(carId);
        else
            mInfiniteBoostCars.erase(carId);
        if (enabled && !wasEnabled)
            return applyInfiniteBoost(error);
        return true;
    }

    bool saveCheckpoint(Checkpoint& out, std::string& error) const override {
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        out.tick = mArena->GetTickCount();
        out.identity = mIdentity;
        out.schemaVersion = kCheckpointSchemaVersion;
        out.architecture = architectureName();
        if (!captureNativeState(*mArena, out.nativeState, error))
            return false;
        if (out.nativeState.empty()) {
            error = "RocketGPU checkpoint produced empty native state";
            return false;
        }
        return true;
    }

    bool restoreCheckpoint(const Checkpoint& checkpoint,
                           std::string& error) override {
        if (!validateCheckpointHeader(checkpoint, error))
            return false;
        std::unique_ptr<Arena> restored;
        if (!restoreNativeState(checkpoint.nativeState, restored, error))
            return false;
        if (restored->GetTickCount() != checkpoint.tick) {
            error = "RocketGPU checkpoint tick mismatch after decode";
            return false;
        }
        std::vector<CarBinding> updated;
        if (!bindLoadedArena(*restored, updated, error))
            return false;
        mArena = std::move(restored);
        mCars = std::move(updated);
        return mInfiniteBoostCars.empty() || applyInfiniteBoost(error);
    }

    bool reset(std::string& error) override {
        if (mInitialState.empty()) {
            error = "RocketGPU simulation has no initial state";
            return false;
        }
        std::unique_ptr<Arena> restored;
        if (!restoreNativeState(mInitialState, restored, error))
            return false;
        if (restored->GetTickCount() != 0) {
            error = "RocketGPU reset state is not at tick 0";
            return false;
        }
        std::vector<CarBinding> updated;
        if (!bindLoadedArena(*restored, updated, error))
            return false;
        mArena = std::move(restored);
        mCars = std::move(updated);
        return mInfiniteBoostCars.empty() || applyInfiniteBoost(error);
    }

    uint64_t getTick() const override {
        return mArena ? mArena->GetTickCount() : 0;
    }

    BackendIdentity getBackendIdentity() const override {
        return mIdentity;
    }

    bool saveFullState(std::vector<uint8_t>& nativeState,
                       std::string& error) const override {
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        return captureNativeState(*mArena, nativeState, error);
    }

    bool loadFullState(const std::vector<uint8_t>& nativeState,
                       std::string& error) override {
        std::unique_ptr<Arena> restored;
        if (!restoreNativeState(nativeState, restored, error))
            return false;
        std::vector<CarBinding> updated;
        if (!bindLoadedArena(*restored, updated, error))
            return false;
        mArena = std::move(restored);
        mCars = std::move(updated);
        return mInfiniteBoostCars.empty() || applyInfiniteBoost(error);
    }

    StateDigest getStateDigest(std::string& error) const override {
        StateDigest digest;
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return digest;
        }
        std::vector<uint8_t> bytes;
        if (!captureNativeState(*mArena, bytes, error))
            return digest;
        uint64_t hash = 1469598103934665603ull;
        for (uint8_t byte : bytes) {
            hash ^= byte;
            hash *= 1099511628211ull;
        }
        digest.tick = mArena->GetTickCount();
        digest.hash = hash;
        digest.bytes = bytes.size();
        return digest;
    }

    bool getDiagnostics(SimulationDiagnostics& out,
                        std::string& error) const override {
        MimitaPerf::Scope diagnosticsScope(
            &MimitaPerf::counters().rocketGetDiagnosticsUs);
        out = SimulationDiagnostics{};
        if (!mArena) {
            error = "RocketGPU simulation is not initialized";
            return false;
        }
        out.tick = mArena->GetTickCount();
        out.capabilities.contacts = true;
        out.capabilities.wheelContacts = true;
        out.capabilities.contactNormals = true;
        out.capabilities.suspension = false;
        out.capabilities.collisionShapes = false;
        out.cars.reserve(mCars.size());
        for (size_t carIndex = 0; carIndex < mCars.size(); ++carIndex) {
            const CarBinding& binding = mCars[carIndex];
            Car* car = findCar(binding);
            if (!car) continue;
            const CarStateCompat state = car->GetState();
            CarDiagnostics diag;
            diag.carId = binding.requestedId;
            diag.entityId = binding.entityId;
            if (carIndex < mAppliedNativeConfigs.size()) {
                diag.nativeConfigAvailable = true;
                diag.nativeConfig = mAppliedNativeConfigs[carIndex];
            }
            diag.onGround = state.isOnGround;
            diag.worldContact = state.worldContact.hasContact;
            if (diag.worldContact)
                diag.worldContactNormal =
                    coreDirectionToMimita(state.worldContact.contactNormal);
            diag.suspensionAvailable = false;
            for (int wheel = 0; wheel < 4; ++wheel) {
                diag.wheels[wheel].contact =
                    state.wheelsWithContact[kCoreToCanonicalWheel[wheel]];
                diag.wheels[wheel].contactNormalValid =
                    diag.wheels[wheel].contact && diag.worldContact;
                if (diag.wheels[wheel].contactNormalValid)
                    diag.wheels[wheel].contactNormal =
                        diag.worldContactNormal;
                diag.wheels[wheel].suspensionAvailable = false;
            }
            out.cars.push_back(std::move(diag));
        }
        return true;
    }

private:
    bool applyInfiniteBoost(std::string& error) {
        if (!mArena) return true;
        try {
            const float maxBoost = mArena->GetMutatorConfig().boost_max;
            auto state = mArena->GetFullState({"car_states"});
            auto boostIt = state.find("car_states.boost");
            if (boostIt == state.end() ||
                boostIt->second.size() < mCars.size() * sizeof(float)) {
                error = "RocketGPU infinite boost field is unavailable";
                return false;
            }
            bool changed = false;
            for (size_t slot = 0; slot < mCars.size(); ++slot) {
                if (mInfiniteBoostCars.count(mCars[slot].requestedId) == 0)
                    continue;
                const size_t offset = slot * sizeof(float);
                float current = 0.0f;
                std::memcpy(&current, boostIt->second.data() + offset,
                            sizeof(float));
                if (current != maxBoost) {
                    std::memcpy(boostIt->second.data() + offset, &maxBoost,
                                sizeof(float));
                    changed = true;
                }
            }
            if (changed) {
                std::map<std::string, std::vector<uint8_t>> patch;
                patch["car_states.boost"] = std::move(boostIt->second);
                mArena->SetFullState(patch);
            }
            return true;
        } catch (const std::exception& e) {
            error = std::string("RocketGPU infinite boost update failed: ") +
                    e.what();
            return false;
        }
    }

    bool createArena(std::unique_ptr<Arena>& out, std::string& error) {
        try {
            ArenaConfig config;
            config.noBallRot = false;
            out.reset(Arena::Create(GameMode::SOCCAR, config, 120.0f));
        } catch (const std::exception& e) {
            error = std::string("RocketGPU arena creation failed: ") + e.what();
            return false;
        }
        if (!out) {
            error = "RocketGPU arena creation returned null";
            return false;
        }
        return true;
    }

    Car* findCar(const CarBinding& binding) const {
        if (!mArena) return nullptr;
        if (Car* car = mArena->GetCar(binding.arenaCarId))
            return car;
        return nullptr;
    }

    bool validateCheckpointHeader(const Checkpoint& checkpoint,
                                  std::string& error) const {
        if (checkpoint.schemaVersion != kCheckpointSchemaVersion) {
            error = "RocketGPU checkpoint schema version mismatch";
            return false;
        }
        if (checkpoint.architecture != architectureName()) {
            error = "RocketGPU checkpoint architecture mismatch";
            return false;
        }
        if (checkpoint.identity.backend != BackendKind::RocketGpu ||
            !sameBackendIdentity(checkpoint.identity, mIdentity)) {
            error = "RocketGPU checkpoint backend identity mismatch";
            return false;
        }
        if (checkpoint.nativeState.empty()) {
            error = "RocketGPU checkpoint has no native state";
            return false;
        }
        return true;
    }

    bool bindLoadedArena(const Arena& arena,
                         std::vector<CarBinding>& updated,
                         std::string& error) const {
        const auto& cars = arena.GetCars();
        if (cars.size() != mCars.size()) {
            error = "RocketGPU loaded state car count mismatch";
            return false;
        }
        updated = mCars;
        for (size_t i = 0; i < updated.size(); ++i) {
            Car* car = cars[i];
            if (!car) {
                error = "RocketGPU loaded state has null car";
                return false;
            }
            // Deserialize preserves order; accept the restored id so a
            // checkpoint can also be restored into a fresh instance.
            updated[i].arenaCarId = car->id;
        }
        if (!arena.ball) {
            error = "RocketGPU loaded state has no ball";
            return false;
        }
        return true;
    }

    ArenaManifest mManifest;
    BackendIdentity mIdentity;
    std::unique_ptr<Arena> mArena;
    std::vector<CarBinding> mCars;
    std::vector<NativeCarConfig> mAppliedNativeConfigs;
    std::vector<uint8_t> mInitialState;
    std::set<uint32_t> mInfiniteBoostCars;
    uint32_t mBallEntityId = 0;
    bool mBindAsActive = true;
    uint64_t mStepOwner = 0;
};

} // namespace

bool validateRocketGpuArena(const RocketGpuSimulationOptions& options,
                            std::string& error) {
    ArenaManifest manifest;
    return resolveArenaRoot(options, manifest, error);
}

bool describeRocketGpu(const RocketGpuSimulationOptions& options,
                       BackendIdentity& identity, std::string& error) {
    ArenaManifest manifest;
    if (!resolveArenaRoot(options, manifest, error)) return false;
    identity = makeIdentity(manifest);
    return true;
}

std::string defaultRocketGpuArenaRoot() {
    ArenaManifest manifest;
    std::string error;
    if (resolveArenaRoot(RocketGpuSimulationOptions{}, manifest, error))
        return manifest.root.string();
    return {};
}

std::unique_ptr<Simulation> createRocketGpuSimulation(
    const SimulationInitialState& initial,
    const RocketGpuSimulationOptions& options,
    std::string& error) {
    ArenaManifest manifest;
    if (!resolveArenaRoot(options, manifest, error)) return nullptr;
    BackendIdentity identity = makeIdentity(manifest);
    auto simulation = std::make_unique<RocketGpuSimulation>(
        std::move(manifest), std::move(identity), options.bindAsActive,
        options.initialStepOwner);
    if (!simulation->initialize(initial, error)) return nullptr;
    return simulation;
}

} // namespace rl_physics
