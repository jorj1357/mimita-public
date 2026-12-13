# Animation pose event and owner map

- **Issue:** `issue-7c963343e9bf` (parent), related `issue-1510df0047db`
- **Task:** `animation-owner-evidence-map`
- **Prepared:** 2026-12-13 (UTC)
- **Observed HEAD:** `3ebf8a17` on `codex/creative-studio`, shared checkout `C:\mimita-v9`
- **Status:** Static source map only. No behavior edit, no runtime sample, no
  proof. Every "candidate" below is a hypothesis to measure, not a diagnosis.

## Purpose

Map the input-to-visible evidence chain for every animation actor path and
record which spec-required good events and bad detectors actually exist at the
current HEAD. This is the prerequisite for `animation-pose-diagnostics`: a
missing emitter or a disabled detector must fail closed as NOT TESTED, never
count as a zero-violation pass.

Chain under test (per actor, same IDs):

```text
accepted move/aim/fire input
  -> fixed simulation tick and pose update
  -> animation sample and gate result
  -> root/limb render interpolation sample
  -> visible final arm/barrel pose
  -> (if firing) shot request -> authoritative hit/miss
```

## Actor paths (observed at HEAD)

| Actor class | Pose update call site | dt source | Tick identity | Render sample |
|---|---|---|---|---|
| Local predicted player (standing/moving) | `src/physics/physics-mini.cpp:566` `updateProceduralAnimation(...)`, reached from `src/sim/simulate-tick.cpp:495` `physicsMainUpdate(*sim.player, ..., TICK_DT)` | fixed `TICK_DT` | `movementSimulationTick`, incremented in `physics-mini.cpp:245/288/334` | `Player::updateModelWorldTransforms()` (`src/entities/player.cpp:220`), then `playerRenderPartTransform` (`src/entities/player-render.cpp:78`) |
| Local predicted player (seated) | `src/sim/simulate-tick.cpp:427` | fixed `TICK_DT` | same | same |
| Local predicted player (dead) | `src/sim/simulate-tick.cpp:586` | fixed `TICK_DT` | same | same |
| Locally simulated NPC | `src/physics/physics-mini.cpp:566` via `NpcSystem::updateOneNpc` → `npc.cpp:4378` `physicsMainUpdate(npc.body, ..., safeDt, 1, navMovement, animateNpc)` | fixed `safeDt` (tick dt) | `npc.body.movementSimulationTick` | `npc.body.updateModelWorldTransforms()` (`npc.cpp:1839/1887/1923`) |
| Remote human replica | `src/network/multiplayer-interpolation.cpp:2165`, called from `updateRenderedReplica` (declared `multiplayer-context.h:1191`), iterated at `multiplayer-interpolation.cpp:2375-2380` | render frame `dt`, or `GAMEPLAY_FIXED_DT * tickDelta` when `animationAdvanceMode==2` / tick-locked NPC | `render.serverTick` from `buildReceiveTimeRender` | `updateModelWorldTransforms()` + previous capture; root written at `multiplayer-interpolation.cpp:1517` |
| Replicated NPC | same as remote human, `multiplayer-interpolation.cpp:2382-2387` | same | same | same |

Render clock: `setAnimationRenderAlpha((float)simClock.alpha())` runs once per
rendered frame at `src/engine/engine-tick-replay.cpp:1125`, and
`playerRenderPartTransform` reads it at `player-render.cpp:81`. Presentation
alpha is therefore live, not pinned at 1.0.

Previous-pose capture is keyed on the actor's simulation tick:
`player.cpp:227-235` captures `previousWorldTransform` only when
`lastWorldTransformCaptureTick != movementSimulationTick`.

## Spec-required events vs actual producers

Source of truth: `docs/specs/animations/animations.md`, sections "No unintended
pose jitter (2026-11-30)" (lines 1294-1354) and "Arm aim stability
(2026-12-02)" (lines 1356-1467).

| Event | Spec role | Producer at HEAD | Fields present | Gate | Verdict |
|---|---|---|---|---|---|
| `anim.pose.interpolation.sampled` | good, ≤1 Hz/actor | none | - | - | **ABSENT** |
| `anim.pose.step.check` | good, sampled | none | - | - | **ABSENT** |
| `anim.pose.tick_pair` | good, edge | none | - | - | **ABSENT** |
| `anim.pose.interpolation.disabled` | bad | none (the `player-render.cpp:126` `step > 8.0f` fallback returns the raw pose with no event on the non-module path; only the module path emits `actor.pose.interpolation` at `player-render.cpp:98`) | step_m, alpha | >8 m, 1 Hz/actor | **ABSENT / SILENT** |
| `anim.pose.snap` | bad | none | - | - | **ABSENT** |
| `anim.pose.tick_pair_mismatch` | bad | none | - | - | **ABSENT** |
| `anim.pose.previous_stale` | bad | none | - | - | **ABSENT** |
| `anim.arm.follow.sampled` | good (may ride on `anim.pose.aim`) | `anim.pose.aim`, `player-animation.cpp:2161` | per-arm `step_deg`, `target_error_deg`, `follow_blend`, camera error, pivot delta, ads state | one diagnostic actor only (`animationTetherDiagnosticActor() == username`), `!dead`, 1000 ms | **PRESENT but gated/missing fields** (`camera_still`, `gait_phase`, `ragdoll`, `dead` absent) |
| `anim.arm.oscillation` | bad | none | - | - | **ABSENT** |
| `anim.arm.snap` | bad | none | - | - | **ABSENT** |
| `anim.arm.target_stale` | bad | none | - | - | **ABSENT** |
| `anim.pose.aim` (arm follow state) | existing | `player-animation.cpp:1836-1925` writes `gArmAimFollow[this]` | correction quats, steps, errors, blends, pivot deltas, `lastTick`, `spawnGeneration` | per fixed tick; only when `response > 1e-4` | **PRESENT** |
| `anim.melee.pose_probe` | existing probe | `player-animation.cpp:356-375` | avatar, authored flags, ragdoll/frozen | 1 Hz global | PRESENT (not smoothness evidence) |
| `anim.ik.foot`, `anim.gait` | existing | `player-animation.cpp:2103/2131` | foot/gait values | diagnostic actor, 1 Hz | PRESENT (idle-plant evidence only) |

`animationTetherDiagnosticActor()` is set through
`setAnimationTetherDiagnosticActor` (`player-avatar-animations.cpp:248`); with
one selected actor, an NPC or remote actor produces no arm-follow sample at
all. Zero samples for an actor row is NOT TESTED.

## Candidate first divergences (hypotheses to measure, not conclusions)

1. **NPC pose advance is strided/skipped, not 60 Hz.**
   `npc.cpp:4370-4377` gates `animateNpc` on a 4 ms budget and
   `kNpcAnimationStride = 2`, so an NPC without a target advances its pose on
   roughly every second tick, while `physicsMainUpdate` still increments
   `movementSimulationTick` and translates the root every tick
   (`physics-mini.cpp:245/288/334`). The spec requires tick-locked NPC playback
   at 60 Hz. Discriminating measurement: `anim.pose.tick_pair` /
   `anim.pose.step.check` on a targetless NPC plus the existing
   `npcAnimationSkipped` telemetry (`npc.cpp:4374-4387`, emitted around
   `npc.cpp:5157`).
2. **Remote limbs update on server-tick change only.**
   `multiplayer-interpolation.cpp:2141` requires `animationTickChanged` before
   calling `updateProceduralAnimation`, and the default `advanceDt = dt` uses
   the render frame delta. The root is receive-time interpolated at
   `multiplayer-interpolation.cpp:1227/1517`. Discriminating measurement:
   `anim.pose.tick_pair` (`root_tick` vs `pose_tick`) and
   `anim.pose.interpolation.sampled` alpha progression.
3. **Silent >8 m previous-pose rejection.**
   `player-render.cpp:115-127` returns the current pose without an event when
   `step > 8.0f`; the prior investigation observed `step_m 8.09`
   (`docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md`).
   Discriminating measurement: `anim.pose.previous_stale` and a counted
   fallback event with the reason.
4. **Arm follow snap/oscillation is invisible.**
   Step, error, blend and pivot deltas are computed and stored
   (`player-animation.cpp:1886-1925`) but no reversal detector exists, and the
   sample is limited to one actor at 1 Hz. Discriminating measurement:
   `anim.arm.oscillation` with an 8-fixed-tick reversal window and
   `camera_still`.

## Not tested

- No live MiMITA process existed during mapping; no runtime sample was taken.
- The published EXE artifact was stale against source at map time; a baseline
  run requires a current published artifact.
- Mace/chainsaw positive control is unmeasured.
- Physical barrel vs camera target is unmapped beyond the existing owner
  (`src/combat/weapon-fire-raycast.cpp:53 computeAim`, `:146 computeAimTarget`);
  no barrel/muzzle vs camera-target sample exists.

## Next discriminating check

Claim `animation-pose-diagnostics` and add the missing samples in the existing
owners (render part transform, remote replica update, NPC tick gate, arm follow
state), then re-run this map's actor rows and record which stage first diverges
per actor class.
