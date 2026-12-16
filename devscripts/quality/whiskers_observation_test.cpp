// Verifies the Whiskers V5 observation encoder and MiMITA->canonical adapter
// against upstream ObsBuilder fixtures for every one of the 462 values.
#include "ai/whiskers-observation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "whiskers_observation_fixtures.inc"

static bool sameBits(float a, float b)
{
    unsigned int ua = 0, ub = 0;
    std::memcpy(&ua, &a, sizeof(ua));
    std::memcpy(&ub, &b, sizeof(ub));
    return ua == ub;
}

int main()
{
    int failures = 0;
    double worstAbs = 0.0;
    double worstRel = 0.0;
    for (int c = 0; c < kWhiskersObservationFixtureCount; ++c) {
        const WhiskersObservationFixture& f = kWhiskersObservationFixtures[c];
        MiMitaWhiskersState state;
        state.ballPosM = {f.ball[0][0], f.ball[0][1], f.ball[0][2]};
        state.ballVelMps = {f.ball[1][0], f.ball[1][1], f.ball[1][2]};
        state.ballAngVel = {f.ball[2][0], f.ball[2][1], f.ball[2][2]};
        state.padCount = f.padCount;
        for (int i = 0; i < f.padCount; ++i) {
            state.pads[i].x = f.pads[i][0];
            state.pads[i].y = f.pads[i][1];
            state.pads[i].z = f.pads[i][2];
            state.pads[i].active = f.pads[i][3] != 0.0f;
            state.pads[i].timeLeft = f.pads[i][4];
        }
        for (int s = 0; s < 6; ++s) {
            const float* r = f.cars[s];
            MiMitaWhiskersVehicle& v = state.cars[s];
            v.present = r[0] != 0.0f;
            v.team = static_cast<int>(r[1]);
            v.posM = {r[2], r[3], r[4]};
            v.velMps = {r[5], r[6], r[7]};
            v.angVelRadPerSec = {r[8], r[9], r[10]};
            v.forward = {r[11], r[12], r[13]};
            v.up = {r[14], r[15], r[16]};
            v.boost0to100 = r[17];
            v.onGround = r[18] != 0.0f;
            v.hasJumped = r[19] != 0.0f;
            v.hasDoubleJumped = r[20] != 0.0f;
            v.hasFlipped = r[21] != 0.0f;
            v.isJumping = r[22] != 0.0f;
            v.isFlipping = r[23] != 0.0f;
            v.canDodge = r[24] != 0.0f;
            v.isSupersonic = r[25] != 0.0f;
            v.isDemoed = r[26] != 0.0f;
            v.dodgeTimeLeft = r[27];
            v.demoTimeLeft = r[28];
            v.lastInput.throttle = r[29];
            v.lastInput.brake = r[30];
            v.lastInput.steer = r[31];
            v.lastInput.pitch = r[32];
            v.lastInput.yaw = r[33];
            v.lastInput.roll = r[34];
            v.lastInput.jump = r[35];
            v.lastInput.boostInput = r[36];
            v.lastInput.handbrake = r[37];
        }
        state.agentSlot = f.agentSlot;

        const WhiskersCanonicalState canonical = whiskersCanonicalFromMimita(state);
        float got[kWhiskersObservationDim] = {};
        float again[kWhiskersObservationDim] = {};
        if (!encodeWhiskersObservation(canonical, got)) {
            std::printf("FAIL %s: encoder rejected state\n", f.name);
            ++failures;
            continue;
        }
        encodeWhiskersObservation(canonical, again);
        if (std::memcmp(got, again, sizeof(got)) != 0) {
            std::printf("FAIL %s: non-deterministic output\n", f.name);
            ++failures;
            continue;
        }
        int mismatches = 0;
        double caseWorstAbs = 0.0;
        int firstBad = -1;
        for (int i = 0; i < kWhiskersObservationDim; ++i) {
            const double expected = f.expected[i];
            const double actual = got[i];
            const double absErr = std::fabs(expected - actual);
            const double relErr = absErr / std::max(std::fabs(expected), 1e-6);
            caseWorstAbs = std::max(caseWorstAbs, absErr);
            worstAbs = std::max(worstAbs, absErr);
            worstRel = std::max(worstRel, relErr);
            const bool ok = absErr <= 1e-4 + 1e-4 * std::fabs(expected);
            if (!ok) {
                if (firstBad < 0)
                    firstBad = i;
                ++mismatches;
                if (mismatches <= 5)
                    std::printf("  %s[%d] expected %.9g got %.9g abs=%.3g\n",
                                f.name, i, expected, actual, absErr);
            }
        }
        if (mismatches != 0) {
            std::printf("FAIL %s: %d/462 mismatches (first index %d)\n",
                        f.name, mismatches, firstBad);
            ++failures;
        } else {
            std::printf("PASS %s: 462/462 values, max_abs=%.3g\n", f.name, caseWorstAbs);
        }
    }

    // Reject invalid agent slots and unset/out-of-range handling.
    WhiskersCanonicalState bad;
    float scratch[kWhiskersObservationDim];
    bad.agentSlot = 6;
    if (encodeWhiskersObservation(bad, scratch)) {
        std::printf("FAIL invalid agent slot accepted\n");
        ++failures;
    }
    if (encodeWhiskersObservation(bad, nullptr)) {
        std::printf("FAIL null output accepted\n");
        ++failures;
    }
    // Pad mapping must round-trip rl_arena canonical positions (z ignored) and
    // reject positions that are not pads.
    const int p0 = whiskersCanonicalPadIndex(0.0f, -35.84f, 0.08f);
    const int p1 = whiskersCanonicalPadIndex(40.96f, -30.72f, 0.08f);
    const int p2 = whiskersCanonicalPadIndex(0.0f, 0.0f, 0.08f);
    if (p0 != 18 || p1 != 30 || p2 >= 0) {
        std::printf("FAIL canonical pad mapping: got %d %d %d\n", p0, p1, p2);
        ++failures;
    }

    std::printf("summary: cases=%d failures=%d worst_abs=%.3g worst_rel=%.3g\n",
                kWhiskersObservationFixtureCount, failures, worstAbs, worstRel);
    return failures == 0 ? 0 : 1;
}
