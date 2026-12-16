// End-to-end Whiskers decision pipeline test against pinned PyTorch references.
#include "ai/whiskers-policy.h"
#include "ai/model-runtime.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

#include "whiskers_observation_fixtures.inc"
#include "whiskers_policy_fixtures.inc"

static MiMitaWhiskersState fixtureState(const WhiskersObservationFixture& f)
{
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
    return state;
}

int main()
{
    const char* rootEnv = std::getenv("MIMITA_REPO_ROOT");
    const std::string root = rootEnv ? rootEnv : ".";
    int failures = 0;
    ModelRuntime& rt = ModelRuntime::shared();
    std::string err;
    if (!rt.initialize(root + "/build/deps/onnxruntime/1.24.3/onnxruntime.dll", &err)) {
        std::printf("FAIL runtime init: %s\n", err.c_str());
        return 1;
    }
    const uint64_t model = rt.loadModel(root + "/config/models/whiskers_v5.json", &err);
    if (model == 0) {
        std::printf("FAIL model load: %s\n", err.c_str());
        return 1;
    }
    if (kWhiskersPolicyFixtureCount != kWhiskersObservationFixtureCount) {
        std::printf("FAIL fixture count mismatch\n");
        return 1;
    }
    std::set<int> actions;
    std::set<int> outputs;
    for (int c = 0; c < kWhiskersPolicyFixtureCount; ++c) {
        const WhiskersObservationFixture& f = kWhiskersObservationFixtures[c];
        const WhiskersPolicyFixture& ref = kWhiskersPolicyFixtures[c];
        if (std::string(f.name) != ref.name) {
            std::printf("FAIL fixture order %s vs %s\n", f.name, ref.name);
            ++failures;
            continue;
        }
        const MiMitaWhiskersState state = fixtureState(f);
        const WhiskersPolicyResult r = runWhiskersPolicy(rt, model, state, false);
        if (!r.ok) {
            std::printf("FAIL %s pipeline: %s\n", f.name, r.error.c_str());
            ++failures;
            continue;
        }
        if (r.actionIndex != ref.actionIndex) {
            std::printf("FAIL %s action ref=%d got=%d\n", f.name, ref.actionIndex,
                        r.actionIndex);
            ++failures;
        }
        if (r.logits.size() != 90) {
            std::printf("FAIL %s logits size %zu\n", f.name, r.logits.size());
            ++failures;
        } else {
            double maxAbs = 0.0;
            int bad = 0;
            for (int i = 0; i < 90; ++i) {
                const double refV = ref.referenceLogits[i];
                const double absErr = std::fabs(refV - r.logits[i]);
                maxAbs = std::max(maxAbs, absErr);
                if (absErr > 1e-5 + 1e-4 * std::fabs(refV))
                    ++bad;
            }
            if (bad != 0) {
                std::printf("FAIL %s: %d logits outside tolerance (max_abs=%.3g)\n",
                            f.name, bad, maxAbs);
                ++failures;
            } else {
                std::printf("PASS %s: action=%d max_abs=%.3g controls=(t%.2f s%.2f b%.0f)\n",
                            f.name, r.actionIndex, maxAbs, r.controls.throttle,
                            r.controls.steer, r.controls.boost ? 1.0 : 0.0);
            }
        }
        // Decoded controls must match the shared action decoder.
        const WhiskersControls decoded = decodeWhiskersAction(r.actionIndex);
        if (r.controls.actionIndex != r.actionIndex ||
            r.controls.throttle != decoded.throttle || r.controls.steer != decoded.steer ||
            r.controls.pitch != decoded.pitch || r.controls.yaw != decoded.yaw ||
            r.controls.roll != decoded.roll || r.controls.jump != decoded.jump ||
            r.controls.boost != decoded.boost || r.controls.handbrake != decoded.handbrake) {
            std::printf("FAIL %s decoded control mismatch\n", f.name);
            ++failures;
        }
        // Command mapping invariants.
        if (r.command.throttle != std::max(0.0f, decoded.throttle) ||
            r.command.brake != std::max(0.0f, -decoded.throttle) ||
            r.command.boost != (decoded.boost ? 1.0f : 0.0f) ||
            r.command.jumpHeld != decoded.jump ||
            r.command.jumpPressed != decoded.jump) {
            std::printf("FAIL %s command mapping\n", f.name);
            ++failures;
        }
        // Held jump from the previous decision must not replay the press edge.
        const WhiskersPolicyResult again = runWhiskersPolicy(rt, model, state, decoded.jump);
        if (!again.ok || again.actionIndex != ref.actionIndex ||
            again.command.jumpPressed) {
            std::printf("FAIL %s jump edge replay\n", f.name);
            ++failures;
        }
        actions.insert(r.actionIndex);
        outputs.insert(r.actionIndex * 1000 + (int)std::lround(r.command.steer * 100));
    }
    if (actions.size() < 2) {
        std::printf("FAIL different states did not produce different actions\n");
        ++failures;
    }
    // State sensitivity: moving the ball changes the encoder input and output logits.
    {
        MiMitaWhiskersState state = fixtureState(kWhiskersObservationFixtures[0]);
        const WhiskersCanonicalState c1 = whiskersCanonicalFromMimita(state);
        float obs1[kWhiskersObservationDim], obs2[kWhiskersObservationDim];
        encodeWhiskersObservation(c1, obs1);
        state.ballPosM = {10.0f, 5.0f, 3.0f};
        const WhiskersCanonicalState c2 = whiskersCanonicalFromMimita(state);
        encodeWhiskersObservation(c2, obs2);
        bool differs = false;
        for (int i = 0; i < kWhiskersObservationDim; ++i)
            if (obs1[i] != obs2[i])
                differs = true;
        if (!differs) {
            std::printf("FAIL observation did not change with state\n");
            ++failures;
        }
        std::vector<float> l1, l2;
        std::string e;
        if (!rt.infer(model, obs1, 1, &l1, &e) || !rt.infer(model, obs2, 1, &l2, &e) ||
            l1 == l2) {
            std::printf("FAIL inference output did not change with state\n");
            ++failures;
        }
    }
    // Invalid handle must fail cleanly.
    {
        const WhiskersPolicyResult r = runWhiskersPolicy(
            rt, 123456, fixtureState(kWhiskersObservationFixtures[0]), false);
        if (r.ok || r.error.empty() || r.actionIndex != -1) {
            std::printf("FAIL invalid handle accepted by pipeline\n");
            ++failures;
        }
    }
    rt.shutdown();
    std::printf("summary: cases=%d distinct_actions=%zu failures=%d\n",
                kWhiskersPolicyFixtureCount, actions.size(), failures);
    return failures == 0 ? 0 : 1;
}
