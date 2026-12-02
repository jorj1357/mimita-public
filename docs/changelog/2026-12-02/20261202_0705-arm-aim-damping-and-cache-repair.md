# Normal-play arm aim damping, mode-wide

Date: 2026-12-02
Agent: arm-aim-stability
Issue: `issue-1510df0047db`
Spec: `docs/specs/animations/animations.md` § "Arm aim stability (2026-12-02)"
Proof: `evidence-61a80ead04f9`

## User request

The user reported that normal-play procedural arms jitter and asked for a
spec-first fix that also covers NPCs with one shared value. They accepted some
arm settle latency and did not require a special on-screen display; they will
check the feel in-game. Contexts: `ctx-8e102b479723`,
`ctx-45813052b070`.

## Change

- Added the spec section and Decision log entry.
- Added `armAimFollowResponseSeconds` to the global, hot-reloadable
  `AnimationRuntimeSettings` (`config/animations/settings.json`, code default
  `0`, shipped value `0.08`). One value applies to players, NPCs, and remote
  replicas.
- Damped the normal-play absolute-arm aim correction in
  `Player::updateProceduralAnimation` at the fixed tick:
  `q = slerp(previous, target, 1 - exp(-dt / response))`, before the skeleton
  write. Spawn generation change, tick gap, death/ragdoll, and >60 deg target
  jumps snap instead of lagging.
- Extended the existing 1 Hz `anim.pose.aim` sample with
  `arm_aim_follow_response_s`, left/right `step_deg`, `target_error_deg`, and
  `follow_blend`.
- No render-only arm pose and no hit/damage authority change.

Files:

| Path | Change |
|---|---|
| `docs/specs/animations/animations.md` | arm aim stability contract, current state, Decision log |
| `src/entities/player-avatar-animations.h` | shared `armAimFollowResponseSeconds` setting |
| `src/entities/player-avatar-animations.cpp` | parse, clamp, and log the setting |
| `config/animations/settings.json` | `armAimFollowResponseSeconds: 0.08` |
| `src/entities/player-animation.cpp` | damped absolute-arm follow and arm sample fields |
| `src/engine/engine-tick-camera.cpp` | content comment only; object-cache repair |

## Build and cache repair

- First attempt compiled 21 TUs but failed on this GLM version's missing
  two-argument `glm::angle`. Replaced it with a local `quatAngleDeg` helper.
- Retry compiled but failed at link with `engineTickCamera`,
  `replayRocketState`, and `gRplx*` undefined. The definitions exist in
  `src/engine/engine-tick-camera.cpp`; this matched the documented cache/link
  fault. A content comment in that file forced its TU to rebuild.
- Generation 957 published: `build/game/generation-957/game-g957.dll`,
  sha256 `cbcfb757de51a6601bafabce553297eb7da34d084b51e3dc404f89f2e6d963c3`,
  47.4 s, compiled 2, no errors. Build notes `f3e1f5f36fd3`,
  `c04f78165791`, `09fef61abde0`; requests `build-request-f073fb8f0e33`
  (failed), `build-request-d2954538d4de` (failed), and
  `build-request-1d46f9db2cc5` (published).

`build/game/current.json` lists only `engine-tick-camera.cpp` because the arm
TU was compiled in the prior link-failed attempt. Both the gen-957 and a5baaa
source snapshots contain `quatAngleDeg`, so the published link uses the fixed
arm source.

## Runtime evidence

- Runtime `arm-aim-proof`, run `20261202_070215_arm-aim-proof`, launch mode 7
  (counter_strike v4 + NPC), generation 957.
- Client journal:
  `logs/2026-12-02/20261202_070215_arm-aim-proof/client-01/events.jsonl`.
- After `anim_tether_probe`, a 180-tick walk, and up/down look commands,
  `anim.pose.aim` reported `arm_aim_follow_response_s = 0.08`,
  `follow_blend = 0.188`, left-arm `step_deg` mostly 0.09-1.8, right-arm
  `step_deg` mostly 0.08-4.33, and `target_error_deg` falling to sub-degree on
  the left and low single digits on the right.
- This proves the shared damped path, the hot-loaded setting, and the new
  sample fields.

## Evidence status

- Source: changed and reviewed.
- Build: proven at generation 957.
- Runtime: event proof `evidence-61a80ead04f9`.
- Human: **not yet accepted**. The user will inspect the in-game feel. A
  matched before/after jitter distribution and an NPC-specific actor sample are
  still open; changing the shared config during the run would have affected
  other agents' live runs.

## Open items

1. Human in-game check while walking and aiming down.
2. Optional before/after run with `armAimFollowResponseSeconds` 0 vs 0.08 at a
   quiet host revision.
3. Phase 2 detectors (`anim.arm.oscillation`, `anim.arm.snap`,
   `anim.arm.target_stale`) per the spec.
4. If the symptom persists, tighten the follow or fix the previous-tick target
   derivation in the absolute-arm block rather than only raising damping.
