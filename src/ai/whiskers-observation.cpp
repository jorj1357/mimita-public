// Whiskers V5 observation encoder. Exact port of the pinned upstream
// whiskers/obs.py ObsBuilder (ball_pred=true, opp_inputs=false).
#include "ai/whiskers-observation.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr float kBaseGlobalDim = 137.0f; // layout before relative pads
constexpr float kFieldX = 4096.0f;
constexpr float kFieldY = 5120.0f;
constexpr float kFieldZ = 2044.0f;
constexpr float kGoalY = 5120.0f;
constexpr float kGoalCenterZ = 321.0f;
constexpr float kDodgeWindow = 1.25f;
constexpr float kDemoTime = 3.0f;
constexpr float kDodgeScale = kDodgeWindow;
constexpr float kDemoScale = kDemoTime;
constexpr float kBallR = 92.75f;
constexpr float kGravity = 650.0f;
constexpr float kBallRestitution = 0.6f;
constexpr float kBallDrag = 0.03f;
constexpr float kDist = 5000.0f;
constexpr float kVel = 2300.0f;
constexpr float kBallVel = 6000.0f;
constexpr float kAng = 5.5f;
constexpr float kBallAng = 6.0f;
constexpr float kBallPredTimes[4] = {0.5f, 1.0f, 1.5f, 2.0f};

constexpr float kPadPositions[kWhiskersPadCount][3] = {
    {0.0f, -4240.0f, 70.0f},      {-1792.0f, -4184.0f, 70.0f},
    {1792.0f, -4184.0f, 70.0f},   {-3072.0f, -4096.0f, 73.0f},
    {3072.0f, -4096.0f, 73.0f},   {-940.0f, -3308.0f, 70.0f},
    {940.0f, -3308.0f, 70.0f},    {0.0f, -2816.0f, 70.0f},
    {-3584.0f, -2484.0f, 70.0f},  {3584.0f, -2484.0f, 70.0f},
    {-1788.0f, -2300.0f, 70.0f},  {1788.0f, -2300.0f, 70.0f},
    {-2048.0f, -1036.0f, 70.0f},  {2048.0f, -1036.0f, 70.0f},
    {0.0f, -1024.0f, 70.0f},      {-3584.0f, 0.0f, 73.0f},
    {-1024.0f, 0.0f, 70.0f},      {1024.0f, 0.0f, 70.0f},
    {3584.0f, 0.0f, 73.0f},       {0.0f, 1024.0f, 70.0f},
    {-2048.0f, 1036.0f, 70.0f},   {2048.0f, 1036.0f, 70.0f},
    {-1788.0f, 2300.0f, 70.0f},   {1788.0f, 2300.0f, 70.0f},
    {-3584.0f, 2484.0f, 70.0f},   {3584.0f, 2484.0f, 70.0f},
    {0.0f, 2816.0f, 70.0f},       {-940.0f, 3308.0f, 70.0f},
    {940.0f, 3308.0f, 70.0f},     {-3072.0f, 4096.0f, 73.0f},
    {3072.0f, 4096.0f, 73.0f},    {-1792.0f, 4184.0f, 70.0f},
    {1792.0f, 4184.0f, 70.0f},    {0.0f, 4240.0f, 70.0f},
};

// Upstream PAD_MIRROR: reverse index for the point-symmetric layout.
int padMirror(int i) { return (kWhiskersPadCount - 1) - i; }

WhiskersVec3 flipV(WhiskersVec3 v, bool orange)
{
    if (orange) {
        v.x = -v.x;
        v.y = -v.y;
    }
    return v;
}

WhiskersVec3 sub(WhiskersVec3 a, WhiskersVec3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

WhiskersVec3 add(WhiskersVec3 a, WhiskersVec3 b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

WhiskersVec3 scale(WhiskersVec3 a, float s)
{
    return {a.x * s, a.y * s, a.z * s};
}

WhiskersVec3 cross(WhiskersVec3 a, WhiskersVec3 b)
{
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

float dot(WhiskersVec3 a, WhiskersVec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float norm(WhiskersVec3 a) { return std::sqrt(dot(a, a)); }

// Right-handed basis rows [fwd, right, up]; local(v) = (dot(fwd,v), dot(right,v), dot(up,v)).
struct Basis {
    WhiskersVec3 fwd, right, up;
    WhiskersVec3 local(WhiskersVec3 v) const
    {
        return {dot(fwd, v), dot(right, v), dot(up, v)};
    }
};

// torch.remainder(x + lim, 4*lim); where m < 2lim: m - lim else 3lim - m.
float fold(float x, float lim)
{
    const double period = 4.0 * lim;
    const double r = std::fmod(static_cast<double>(x) + lim, period);
    const double m = r < 0.0 ? r + period : r;
    return static_cast<float>(m < 2.0 * lim ? m - lim : 3.0 * lim - m);
}

WhiskersVec3 ballPath(WhiskersVec3 pos, WhiskersVec3 vel, float t)
{
    const double f = (1.0 - std::exp(-static_cast<double>(kBallDrag) * t)) / kBallDrag;
    const float x = fold(static_cast<float>(pos.x + vel.x * f), kFieldX - kBallR);
    const float y = fold(static_cast<float>(pos.y + vel.y * f), kFieldY - kBallR);
    const float z0 = std::max(pos.z, kBallR);
    const float vz = vel.z;
    const float tb = (vz + std::sqrt(vz * vz + 2.0f * kGravity * (z0 - kBallR))) / kGravity;
    const float zFree = z0 + vz * t - 0.5f * kGravity * t * t;
    const float rebound = -kBallRestitution * (vz - kGravity * tb);
    const float s = std::max(t - tb, 0.0f);
    const float z = t < tb ? zFree : kBallR + rebound * s - 0.5f * kGravity * s * s;
    return {x, y, std::clamp(z, kBallR, kFieldZ - kBallR)};
}

} // namespace

int whiskersCanonicalPadIndex(float xM, float yM, float /*zM*/)
{
    // MiMITA world (x long, y lateral, z up) -> Whiskers (X width, Y length):
    // X = -y, Y = x (metres * 100 = uu).
    const float xUu = -yM * kWhiskersMetersToUu;
    const float yUu = xM * kWhiskersMetersToUu;
    int best = -1;
    float bestD2 = 1e30f;
    for (int i = 0; i < kWhiskersPadCount; ++i) {
        const float dx = xUu - kPadPositions[i][0];
        const float dy = yUu - kPadPositions[i][1];
        const float d2 = dx * dx + dy * dy;
        if (d2 < bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    return bestD2 <= 25.0f * 25.0f ? best : -1;
}

WhiskersCanonicalState whiskersCanonicalFromMimita(const MiMitaWhiskersState& in)
{
    WhiskersCanonicalState out;
    auto posToUu = [](WhiskersVec3 p) -> WhiskersVec3 {
        return {-p.y * kWhiskersMetersToUu,
                p.x * kWhiskersMetersToUu,
                p.z * kWhiskersMetersToUu};
    };
    auto dirToUu = [](WhiskersVec3 v) -> WhiskersVec3 {
        // Proper rotation +90 deg about z: (x,y,z) -> (-y,x,z).
        return {-v.y, v.x, v.z};
    };
    out.arena.ballPos = posToUu(in.ballPosM);
    out.arena.ballVel = scale(dirToUu(in.ballVelMps), kWhiskersMetersToUu);
    out.arena.ballAngVel = dirToUu(in.ballAngVel);
    out.arena.padActive.fill(0.0f);
    out.arena.padTimeLeft.fill(0.0f);
    for (int i = 0; i < in.padCount && i < kWhiskersPadCount; ++i) {
        const MiMitaWhiskersPad& pad = in.pads[i];
        const int canonical = whiskersCanonicalPadIndex(pad.x, pad.y, pad.z);
        if (canonical < 0)
            continue;
        out.arena.padActive[canonical] = pad.active ? 1.0f : 0.0f;
        out.arena.padTimeLeft[canonical] = std::max(0.0f, pad.timeLeft);
    }
    for (int i = 0; i < kWhiskersMaxCars; ++i) {
        const MiMitaWhiskersVehicle& src = in.cars[i];
        WhiskersCanonicalCar& dst = out.cars[i];
        dst.present = src.present;
        dst.team = static_cast<float>(src.team);
        dst.pos = posToUu(src.posM);
        dst.vel = scale(dirToUu(src.velMps), kWhiskersMetersToUu);
        dst.angVel = dirToUu(src.angVelRadPerSec);
        dst.forward = dirToUu(src.forward);
        dst.up = dirToUu(src.up);
        dst.boost = src.boost0to100;
        dst.onGround = src.onGround;
        dst.hasJumped = src.hasJumped;
        dst.hasDoubleJumped = src.hasDoubleJumped;
        dst.hasFlipped = src.hasFlipped;
        dst.isJumping = src.isJumping;
        dst.isFlipping = src.isFlipping;
        dst.canDodge = src.canDodge;
        dst.isSupersonic = src.isSupersonic;
        dst.isDemoed = src.isDemoed;
        dst.dodgeTimeLeft = src.dodgeTimeLeft;
        dst.demoTimeLeft = src.demoTimeLeft;
    }
    out.agentSlot = in.agentSlot;
    const MiMitaWhiskersVehicle& me = in.cars[std::clamp(in.agentSlot, 0, kWhiskersMaxCars - 1)];
    const MiMitaWhiskersInput& ctl = me.lastInput;
    out.prevControls = {
        std::clamp(ctl.throttle - ctl.brake, -1.0f, 1.0f),
        std::clamp(ctl.steer, -1.0f, 1.0f),
        std::clamp(ctl.pitch, -1.0f, 1.0f),
        std::clamp(ctl.yaw, -1.0f, 1.0f),
        std::clamp(ctl.roll, -1.0f, 1.0f),
        std::clamp(ctl.jump, 0.0f, 1.0f),
        std::clamp(ctl.boostInput, 0.0f, 1.0f),
        std::clamp(ctl.handbrake, 0.0f, 1.0f),
    };
    return out;
}

bool encodeWhiskersObservation(const WhiskersCanonicalState& state, float* out)
{
    if (!out || state.agentSlot < 0 || state.agentSlot >= kWhiskersMaxCars)
        return false;
    float* dst = out;
    auto push = [&dst](float v) { *dst++ = v; };
    auto push3 = [&](WhiskersVec3 v) { push(v.x); push(v.y); push(v.z); };

    const WhiskersCanonicalCar& me = state.cars[state.agentSlot];
    const WhiskersCanonicalArena& ar = state.arena;
    const bool orange = me.team > 0.5f;

    const WhiskersVec3 pos = flipV(me.pos, orange);
    const WhiskersVec3 vel = flipV(me.vel, orange);
    const WhiskersVec3 angVel = flipV(me.angVel, orange);
    const WhiskersVec3 fwd = flipV(me.forward, orange);
    const WhiskersVec3 up = flipV(me.up, orange);
    const WhiskersVec3 right = cross(up, fwd);
    const Basis basis{fwd, right, up};
    const WhiskersVec3 posScale{kFieldX, kFieldY, kFieldZ};

    const WhiskersVec3 bpos = flipV(ar.ballPos, orange);
    const WhiskersVec3 bvel = flipV(ar.ballVel, orange);
    const WhiskersVec3 bang = flipV(ar.ballAngVel, orange);
    const WhiskersVec3 rel = sub(bpos, pos);
    const WhiskersVec3 rvel = sub(bvel, vel);

    std::array<float, kWhiskersPadCount> padActive = ar.padActive;
    std::array<float, kWhiskersPadCount> padLeft = ar.padTimeLeft;
    if (orange) {
        for (int i = 0; i < kWhiskersPadCount; ++i) {
            padActive[i] = ar.padActive[padMirror(i)];
            padLeft[i] = ar.padTimeLeft[padMirror(i)];
        }
    }

    // Global block (273 values, then ball prediction +24 = 297).
    push(pos.x / posScale.x); push(pos.y / posScale.y); push(pos.z / posScale.z);
    push3(scale(vel, 1.0f / kVel));
    push3(scale(angVel, 1.0f / kAng));
    push3(fwd);
    push3(up);
    const WhiskersVec3 localVel = basis.local(vel);
    const WhiskersVec3 localAng = basis.local(angVel);
    push3(scale(localVel, 1.0f / kVel));
    push3(scale(localAng, 1.0f / kAng));
    push(me.boost / 100.0f);
    push(me.onGround ? 1.0f : 0.0f);
    push(me.hasJumped ? 1.0f : 0.0f);
    push(me.hasDoubleJumped ? 1.0f : 0.0f);
    push(me.hasFlipped ? 1.0f : 0.0f);
    push(me.isJumping ? 1.0f : 0.0f);
    push(me.isFlipping ? 1.0f : 0.0f);
    push(me.canDodge ? 1.0f : 0.0f);
    push(me.isSupersonic ? 1.0f : 0.0f);
    push(me.isDemoed ? 1.0f : 0.0f);
    push(me.dodgeTimeLeft / kDodgeScale);
    push(me.demoTimeLeft / kDemoScale);
    push(bpos.x / posScale.x); push(bpos.y / posScale.y); push(bpos.z / posScale.z);
    push3(scale(bvel, 1.0f / kBallVel));
    push3(scale(bang, 1.0f / kBallAng));
    push3(scale(rel, 1.0f / kDist));
    push3(scale(basis.local(rel), 1.0f / kDist));
    push3(scale(rvel, 1.0f / kVel));
    push3(scale(basis.local(rvel), 1.0f / kVel));
    push(norm(rel) / kDist);
    const WhiskersVec3 oppGoal{0.0f, kGoalY, kGoalCenterZ};
    const WhiskersVec3 ownGoal{0.0f, -kGoalY, kGoalCenterZ};
    push3(scale(basis.local(sub(oppGoal, pos)), 1.0f / kDist));
    push3(scale(basis.local(sub(ownGoal, pos)), 1.0f / kDist));
    for (int i = 0; i < kWhiskersPadCount; ++i)
        push(padActive[i]);
    for (int i = 0; i < kWhiskersPadCount; ++i)
        push(padLeft[i] / 10.0f);
    for (int i = 0; i < 8; ++i)
        push(state.prevControls[i]);
    for (int i = 0; i < kWhiskersPadCount; ++i) {
        const WhiskersVec3 padPos{kPadPositions[i][0], kPadPositions[i][1], kPadPositions[i][2]};
        push3(scale(basis.local(sub(padPos, pos)), 1.0f / kDist));
    }
    for (int i = 0; i < kWhiskersPadCount; ++i) {
        const WhiskersVec3 padPos{kPadPositions[i][0], kPadPositions[i][1], kPadPositions[i][2]};
        push(norm(sub(padPos, pos)) / kDist);
    }
    // ball_pred: absolute prediction in pos_scale, then relative to self in car frame.
    for (int k = 0; k < 4; ++k) {
        const WhiskersVec3 path = ballPath(bpos, bvel, kBallPredTimes[k]);
        push(path.x / posScale.x); push(path.y / posScale.y); push(path.z / posScale.z);
    }
    for (int k = 0; k < 4; ++k) {
        const WhiskersVec3 path = ballPath(bpos, bvel, kBallPredTimes[k]);
        push3(scale(basis.local(sub(path, pos)), 1.0f / kDist));
    }
    // Other car slots [5 x 33].
    for (int slot = 0; slot < kWhiskersMaxCars; ++slot) {
        if (slot == state.agentSlot)
            continue;
        const WhiskersCanonicalCar& oth = state.cars[slot];
        const WhiskersVec3 opos = flipV(oth.pos, orange);
        const WhiskersVec3 ovel = flipV(oth.vel, orange);
        const WhiskersVec3 ofwd = flipV(oth.forward, orange);
        const WhiskersVec3 oup = flipV(oth.up, orange);
        const float present = oth.present ? 1.0f : 0.0f;
        const float mate = (oth.team == me.team ? 1.0f : 0.0f) * present;
        const WhiskersVec3 orel = sub(opos, pos);
        const WhiskersVec3 orvel = sub(ovel, vel);
        const WhiskersVec3 oball = sub(bpos, opos);
        float row[kWhiskersCarFeatureDim];
        int r = 0;
        auto p1 = [&row, &r](float v) { row[r++] = v; };
        auto p3 = [&row, &r](WhiskersVec3 v) { row[r++] = v.x; row[r++] = v.y; row[r++] = v.z; };
        p1(present);
        p1(mate);
        p3(scale(orel, 1.0f / kDist));
        p3(scale(basis.local(orel), 1.0f / kDist));
        p3(scale(orvel, 1.0f / kVel));
        p3(scale(basis.local(orvel), 1.0f / kVel));
        p3(scale(ovel, 1.0f / kVel));
        p3(ofwd);
        p3(oup);
        p1(oth.boost / 100.0f);
        p1(oth.onGround ? 1.0f : 0.0f);
        p1(oth.canDodge ? 1.0f : 0.0f);
        p1(oth.isSupersonic ? 1.0f : 0.0f);
        p1(oth.isDemoed ? 1.0f : 0.0f);
        p1(norm(orel) / kDist);
        p3(scale(oball, 1.0f / kDist));
        p1(norm(oball) / kDist);
        for (int i = 0; i < r; ++i)
            push(row[i] * present);
    }
    return static_cast<int>(dst - out) == kWhiskersObservationDim;
}
