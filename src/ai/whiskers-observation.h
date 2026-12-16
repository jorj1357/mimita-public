// Whiskers V5 observation encoder (462 float32 values).
// Port of the pinned upstream whiskers/obs.py (ball_pred=true, opp_inputs=false)
// and whiskers/state.py constants at commit c301ec471a6b94c0f61d4256e334f5baef6ecd0d.
// Dependency-closed: no game headers, no Python runtime, no physics.
#pragma once

#include <array>
#include <cstdint>

constexpr int kWhiskersObservationDim = 462;
constexpr int kWhiskersGlobalDim = 297;      // 273 + 24 ball prediction
constexpr int kWhiskersBaseGlobalDim = 273;
constexpr int kWhiskersOtherSlots = 5;
constexpr int kWhiskersCarFeatureDim = 33;
constexpr int kWhiskersPadCount = 34;
constexpr int kWhiskersMaxCars = 6;
constexpr float kWhiskersMetersToUu = 100.0f; // 1 uu = 0.01 m

struct WhiskersVec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// Canonical state in the upstream frame/units:
// uu, uu/s, rad/s; blue defends -y and orange defends +y; team 0 blue, 1 orange.
struct WhiskersCanonicalArena {
    WhiskersVec3 ballPos;
    WhiskersVec3 ballVel;
    WhiskersVec3 ballAngVel;
    std::array<float, kWhiskersPadCount> padActive{};   // 0/1
    std::array<float, kWhiskersPadCount> padTimeLeft{}; // seconds
};

struct WhiskersCanonicalCar {
    bool present = false;
    float team = 0.0f;
    WhiskersVec3 pos;
    WhiskersVec3 vel;
    WhiskersVec3 angVel;
    WhiskersVec3 forward;
    WhiskersVec3 up;
    float boost = 0.0f; // 0..100
    bool onGround = false;
    bool hasJumped = false;
    bool hasDoubleJumped = false;
    bool hasFlipped = false;
    bool isJumping = false;
    bool isFlipping = false;
    bool canDodge = false;
    bool isSupersonic = false;
    bool isDemoed = false;
    float dodgeTimeLeft = 0.0f; // seconds
    float demoTimeLeft = 0.0f;  // seconds
};

struct WhiskersCanonicalState {
    WhiskersCanonicalArena arena;
    std::array<WhiskersCanonicalCar, kWhiskersMaxCars> cars;
    int agentSlot = 0;
    std::array<float, 8> prevControls{}; // throttle,steer,pitch,yaw,roll,jump,boost,handbrake
};

// MiMITA world state input (metres / m/s / rad/s, x = long axis, blue -x, z up).
struct MiMitaWhiskersPad {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool active = true;
    float timeLeft = 0.0f; // seconds remaining
};

struct MiMitaWhiskersInput {
    // Raw MiMITA VehicleInput-shaped channels [0..1] for throttle/brake,
    // [-1..1] for steer/pitch/yaw/roll, [0..1] for jump/boost/handbrake.
    float throttle = 0.0f;
    float brake = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float jump = 0.0f;
    float boostInput = 0.0f;
    float handbrake = 0.0f;
};

struct MiMitaWhiskersVehicle {
    bool present = false;
    int team = 0; // 0 blue, 1 orange
    WhiskersVec3 posM;
    WhiskersVec3 velMps;
    WhiskersVec3 angVelRadPerSec;
    WhiskersVec3 forward;
    WhiskersVec3 up;
    float boost0to100 = 0.0f;
    bool onGround = false;
    bool hasJumped = false;
    bool hasDoubleJumped = false;
    bool hasFlipped = false;
    bool isJumping = false;
    bool isFlipping = false;
    bool canDodge = false;
    bool isSupersonic = false;
    bool isDemoed = false;
    float dodgeTimeLeft = 0.0f;
    float demoTimeLeft = 0.0f;
    MiMitaWhiskersInput lastInput;
};

struct MiMitaWhiskersState {
    WhiskersVec3 ballPosM;
    WhiskersVec3 ballVelMps;
    WhiskersVec3 ballAngVel;
    std::array<MiMitaWhiskersPad, kWhiskersPadCount> pads;
    int padCount = 0;
    std::array<MiMitaWhiskersVehicle, kWhiskersMaxCars> cars;
    int agentSlot = 0;
};

// Pure canonical encoder: exact port of upstream ObsBuilder with
// ball_pred=true and opp_inputs=false. Returns false if agentSlot is out of range.
bool encodeWhiskersObservation(const WhiskersCanonicalState& state,
                               float* out /* kWhiskersObservationDim */);

// MiMITA world metres -> canonical Whiskers frame/units and observation.
// Pad map is matched to the canonical 34-pad layout by position.
WhiskersCanonicalState whiskersCanonicalFromMimita(const MiMitaWhiskersState& state);

// Canonical index of the pad nearest to a MiMITA world position, or -1.
int whiskersCanonicalPadIndex(float xM, float yM, float zM);
