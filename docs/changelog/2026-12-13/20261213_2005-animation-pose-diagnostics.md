# Changelog: animation pose and arm smoothness diagnostics

## Task

- Date: 2026-12-13 (UTC)
- Issue: issue-7c963343e9bf (parent), related issue-1510df0047db
- Agent: animation-smoothness-impl
- Tasks: animation-owner-evidence-map (complete), animation-pose-diagnostics (in progress)
- Status: owner/event map recorded and the missing pose and arm detectors are
  implemented in source. No build has published with them yet, no runtime sample
  exists, and no behavior was tuned. Gate 1 is NOT TESTED.

# Decision record

- Problem: The animation spec defines a diagnosis contract with two good-event
  families and seven bad detectors, but at HEAD only `anim.pose.aim`,
  `anim.pose.clearance`, and `anim.pose.weapon_blocked` existed. `anim.pose.aim` was
  limited to one configured diagnostic actor, at 1 Hz, with dead actors excluded, and
  the `>8 m` previous-pose fallback returned a raw pose with no event. Jitter therefore
  could not be attributed to a stage, and "zero violations" could be claimed from an
  absent detector.
- Options considered:
  1. Tune pose and aim damping from the user report directly - rejected because measurement cannot attribute the first divergence to a stage, so any change would be an untested guess that cannot be preserved as a regression.
  2. Add a parallel animation-jitter logging owner - rejected because `Player::updateModelWorldTransforms`, `playerRenderPartTransform`, `updateRenderedReplica`, and `ArmAimFollowState` already own the data, and a second owner would duplicate sampling and drift from it.
  3. Extend the existing owners with bounded read-only detectors and widen the existing 1 Hz sample gate - chosen.
- Why this option: every actor class (local predicted player, local NPC, remote human, remote NPC) passes the same pose-transform owner before presentation, so one sampler there covers all of them with actor identity, while tick-pair truth only exists where the pose-advance decision is made.
- Chosen behavior: detectors are edge-triggered, capped at one event per second per actor, and the arm detectors select the configured diagnostic actor plus at most four recently active actors. The `anim.pose.aim`/`anim.ik.foot`/`anim.gait`/`anim.pose.clearance` gate now uses the same bounded selection instead of one actor, which is what makes an NPC or remote row samplable at all.
- Falsifiable check: a pinned run shows `anim.pose.step.check`, `anim.pose.interpolation.sampled`, `anim.pose.tick_pair`, and `anim.pose.aim` for the local player, a local NPC, and a remote actor; a deliberately strided or budget-skipped pose makes `anim.pose.tick_pair_mismatch` fire; removing the emitters makes the matching regression assertion fail as NOT TESTED rather than pass. None of these checks has been run yet.

## Measured hypotheses this instrumentation discriminates

All are hypotheses to measure, not conclusions:

1. `src/npc/npc.cpp:4370-4377` gates a targetless NPC's animation on a 4 ms budget and
   a two-tick stride while `movementSimulationTick` still advances and the root still
   moves every tick. The animation spec requires tick-locked NPC playback at 60 Hz.
2. `src/network/multiplayer-interpolation.cpp:2130-2141` strides remote limb updates
   by render distance (1/2/4 ticks) while the root is receive-time interpolated, so
   limbs can be sampled on an older tick pair than the root.
3. Remote replicas never advance `movementSimulationTick`, so
   `src/entities/player.cpp:227-235` captures `previousWorldTransform` only once and
   `src/entities/player-render.cpp` then rejects it at `>8 m`, presenting a raw pose.
4. Arm follow step, residual error, and blend were computed but had no reversal, snap,
   or stale-target detector.

## Changed work

| Path | Change |
|---|---|
| `docs/investigations/2026-12-13-animation-pose-event-owner-map.md` | New actor/event/owner map and candidate first divergences |
| `docs/specs/animations/animations.md` | Detector constants and 2026-12-13 decision log entry |
| `src/entities/player.cpp` | `anim.pose.step.check`, `anim.pose.snap`, `anim.pose.previous_stale` in `updateModelWorldTransforms` |
| `src/physics/physics-mini.cpp` | `anim.pose.tick_pair`, `anim.pose.tick_pair_mismatch` for local player and local NPC |
| `src/network/multiplayer-interpolation.cpp` | `anim.pose.tick_pair`, `anim.pose.tick_pair_mismatch` for remote replicas |
| `src/entities/player-render.cpp` | `anim.pose.interpolation.sampled`, `.interpolation.disabled`, `.previous_stale` (>8 m guard) |
| `src/entities/player-animation.cpp` | `anim.arm.oscillation`, `.arm.snap`, `.arm.target_stale`, extra `anim.pose.aim` fields, bounded sample gate |
| `devscripts/scenarios/animation_pose_smoothness_walk_v1.json` | Local-player walk/stop/reverse/strafe scenario with the new-event assertions |
| `devscripts/quality/test_animation_pose_assertions.py` | 12 positive/negative evaluator fixtures for the new events |
| `docs/regressions/animations/README.md` | Missing animation regression index plus the scenario/assertion register |
| `docs/regressions/README.md` | Link the animations domain index |

- `docs/investigations/2026-12-13-animation-pose-event-owner-map.md`: actor path table,
  spec-event vs producer table, candidate first divergences, and what is not tested.
- `docs/specs/animations/animations.md`: detector constants paragraph in the arm aim
  diagnosis contract; Decision log entry "2026-12-13 - Detectors report
  stale/interpolated poses instead of hiding them".
- `src/entities/player.cpp`: sampler uses `AnimTick::simTicksToSeconds(1.0f)` and the
  provisional 2 world-units-per-metre scale recorded in each sample.
- `src/physics/physics-mini.cpp`: tick pair keyed on whether `updateAnimation` ran, so
  a strided or budget-skipped NPC pose is visible.
- `src/network/multiplayer-interpolation.cpp`: tick pair carries
  `declared_stride_ticks` and `lod_distance_m` so documented work-avoidance is not
  reported as a defect while a beyond-stride lag is.
- `src/entities/player-render.cpp`: interpolation sample plus the previously silent
  `>8 m` fallback event.
- `src/entities/player-animation.cpp`: arm detectors plus the additional `anim.pose.aim`
  fields (`camera_still`, `camera_step_deg`, `ragdoll`, `dead`, `pose_tick`,
  `gait_phase`).
- Build notes queued: `344442f1de93` (five diagnostic files) and `ec6cfaf86fa1`
  (`src/entities/player.cpp`). No separate build request was filed because another
  agent's approved request was already queued and the Mode 3 batch owns the build; the
  saved compiler inputs join that batch.

## Validation and limits

- Source evidence only: files were read and edited; no compiler was invoked and no
  executable was launched by this session.
- `python -m unittest devscripts.quality.test_animation_pose_assertions` passes 12
  fixtures (coverage, absence, exact boundary and just-outside, tick-pair stride,
  wrong actor identity, setup-only exclusion, reordered sequence, pinned alpha).
- `dev-loop.py --scenario-explain` parses the new scenario, including its launch map,
  seven steps, and five assertions.
- `python devscripts/changelog.py --validate` passes for this file.
- A whole-game DLL rebuild was already running when the inputs were saved; files saved
  during it are expected to go to the next batch. Published-artifact inclusion is
  unverified at the time of writing, and two subsequent DLL attempts failed in an
  unrelated RocketSim dependency TU (issue-9b0d1593fdd1), so no generation with these
  emitters has published.
- The fixture proof is evaluator proof only. No `anim.pose.*` runtime sample, no
  scenario row has been run, no mutation proof exists, and no human acceptance exists.
  Runtime behavior is unchanged by design: every added statement reads state and writes
  only log events.
- The arm detector tolerance (1.0 deg), minimum correction delta (0.05 deg), camera
  stillness step (0.05 deg), and snap floor (5 deg) are detector thresholds, not pose
  tuning; they are recorded in the spec and emitted in each bad event so a sample can
  be re-evaluated without a rebuild.

## Baseline run (2026-12-13, generation 1215)

Pinned: EXE artifact `2026-12-13T22:06:25.736983Z`, game DLL generation **1215**
(`sha256 8c512cf8…`, `flags_identity efd78c1734aaf4da`), isolated run
`20261213_222404`, scenario `animation_pose_smoothness_walk_v1`.

The published DLL was verified to contain all five diagnostic modules by searching
`build/game/generation-1215/game-g1215.dll` for each event literal.

Measured, and what it does **not** prove:

- Interpolation is healthy: `anim.pose.interpolation.sampled` n=101, alpha
  1.2e-15…0.996, `alpha_pinned` never true, every part has a previous pose.
- `anim.pose.previous_stale` 0 on the client, so the `>8 m` render guard did not fire
  in this run (module-handled actors bypass that guard).
- `anim.pose.step.check` reported ~1228-1230 m steps for every NPC sample with
  `parts=6`. That magnitude equals the actor's world-position magnitude, i.e. the
  previous part transform was unset/frozen. The 358 `anim.pose.snap` events are
  dominated by that artifact.
- `anim.pose.tick_pair_mismatch` n=777, almost all `npc_remote`, split between the
  documented 2-4 tick LOD stride and lags of 901/1101 that are the far-actor freeze,
  so the detector conflated a design tradeoff with a defect.
- `anim.arm.oscillation` n=2 and `anim.arm.snap` n=28 all landed on spawn ticks
  (`pose_tick` 0/4/8); a 60 deg allowed target jump at a 0.08 s response legitimately
  steps ~11 deg, so these were boundary false positives.
- `anim.arm.target_stale` n=13 were static-aim straight-line walks, not stale targets.

Follow-up calibration in the same session (source, unbuilt at the time of writing):
unset/frozen previous transforms are classified as `previous_stale`
(`reason: previous_pose_unset_or_frozen`) and removed from the snap detector; actor
class is derived from the pose tick so replicas stop being labelled local; arm
detectors require an eight-tick settled window after a boundary; the arm snap budget
now compares against the expected damped step (`jumpDeg * appliedBlend`); target
staleness additionally requires the body to rotate while the target does not; and the
remote tick pair classifies beyond-150 m actors as `frozen_by_lod` instead of a
mismatch.

## User decisions recorded in this session

- **Distant actor limb cadence (2026-12-13):** the user accepted that mid- and
  far-range actors may present limb poses below 60 Hz. Recorded in
  `docs/specs/animations/animations.md` decision log. The 60 Hz tick-lock requirement
  applies to the local predicted player and the near presentation band; a tick-pair lag
  within the declared stride is not a defect, and `anim.pose.tick_pair_mismatch` must
  stay zero.
- **Gate 2 timing:** the user will perform the visible acceptance after the
  implementation is complete, on one pinned candidate.

## Arm solve trace (generation 1221, run 20261213_234003, horde mode 44)

`anim.arm.solve.trace` (1/s/actor on over-budget arm ticks) falsified the pivot-crossing
hypothesis and named the mechanism:

- `step_deg == expected_step_deg` on every sample (5.08/5.08, 26.81/26.81, 10.40/10.40):
  the applied correction is the intended damped step, not an undamped snap.
- `aim_dir_delta_deg` 0.09-0.94: the camera/aim direction is still, so the target does not
  flip.
- `target_jump_deg` up to 57.7 while the camera moves 0.3: the full correction itself
  moves, because it is solved against `restQuat`/`currentDir`, which follow the gait clip
  every tick.
- `current_to_target_deg` stays 19-34 every sampled tick.

World-space evidence (the trustworthy metric): 1079 over-budget `npc_local` step samples
across 77 actors, about 14 each, **all at `pose_tick > 60`** (p50 654) — sustained, not
spawn placement. Arms are 631 of 1079; step p50 0.33 m/tick (~16 deg at a 1.27 m lever).

Consequence for the diagnostics: `anim.arm.snap`/`anim.arm.oscillation` measure the local
clip-relative correction and are basis-dependent; they cannot separate a visible swing from
a basis rotation. The world-space `anim.pose.step.check` is the arm-row metric until a
world-direction witness is added.

Fix under test: steer a world-space arm direction toward the camera target with the
configured response, then solve the per-tick rotation to that steered direction, so the
correction stops chasing the gait basis. Head, legs, exclusive action poses and hit poses
are unchanged. The first build failed on a scope error (`follow` not yet declared) and was
corrected by giving the steer state its own map; it is not proven until the horde run shows
the over-budget arm steps and `current_to_target_deg` falling.

## Lever/root discriminator (generation 1225, run 20261214_001146)

The `node_index`/`parent_node`/`lever_m`/`implied_rotation_deg` fields decided it:
on all 178 over-budget `npc_local` samples `parent_node` is `torso`, the lever is
0.28-0.38 m, the implied rotation is 46 deg median (max 180), and every part in a
sample shares the same `pose_tick`. Similar step magnitudes across arms, head and
legs at speeds 1.2-9.6 m/s mean the **whole body translated in one tick**; the
lever-based rotation is meaningless for a translation.

So the arm/NPC over-budget row was measuring root displacement (containment,
collision, navigation correction or a declared boundary), not limb articulation.
The three falsified arm hypotheses were all chasing that transient. The metric is
now pose-relative: the actor's root delta is subtracted and reported separately as
`root_step_m`, so a body correction is its own class. No arm behavior change is in
the tree.

## Local camera 60 Hz staircase (generation 1230, run 20261214_005450)

The user described the snapping as "60hz movement ... tick 1 then tick 2". Measured
with the new `camera.render.step_probe`: in every moving window the camera occupied
**55-61 distinct positions per second** while the same second rendered **62-316
frames**. The view is quantized to the fixed tick.

Cause: `src/engine/engine-tick-camera.cpp` anchors the camera to the fixed-tick
`player.pos` at four sites. The pose interpolates with `animationRenderAlpha()`;
the observer did not. This is why the authored mace (camera-space viewmodel) looks
smooth while the world and body appear to step.

Fix, published in generation 1233 and measured (run `20261214_011122`): a
presentation-only interpolated camera anchor (previous tick -> current at the pose
alpha, existing 8-unit teleport guard). Moving windows now show distinct camera
positions median 109 and max 403, with many windows at ratio 1.000, versus the
55-61 before. Arm metrics unchanged on the same run (oscillation 1, arm step p50
6.42, local snaps 3).

Arm clamp (same run, generation 1230): `anim.arm.solve.trace` step_deg p50 6.37,
max 10.9 (previously max 34-79); `anim.arm.oscillation` 1 (previously 11-19);
local-player snaps 4 versus 48 in the user's live combat session. Bounding the
per-tick change of the applied absolute-arm correction to
`max(5 deg, camera_step + 5 deg)` removed the large arm flail on the measured
metric without changing the target derivation.

## Remaining work

### Generation 1217 and 1218 pinned runs (same scenario)

| Measure | 1216 | 1217 | 1218 |
|---|---|---|---|
| `anim.pose.tick_pair_mismatch` | 797 | 683 | **0** |
| `anim.pose.previous_stale` | 386 | 106 | 95 (all `npc_replica`, frozen/culled) |
| `anim.pose.snap` | 89 | 215 | 99 |
| `anim.arm.snap` | 0 | 0 | 0 |
| `anim.arm.target_stale` | 0 | 4 | 0 |
| `anim.arm.oscillation` | 2 | 11 | 8 |
| `npc_local` step overflow | n/a | 89 | 42 |

- The replica pose-tick fix (1217) and the presented-lag report (1218) reduced tick-pair
  mismatch to **zero**, so the earlier 683 mismatches were the pre-update measurement
  point, not a defect. Freeze resume is now its own class.
- `npc_local` limb steps over budget are the strongest remaining evidence: 89 samples and
  215 snaps on 1217, still 42/92 on 1218 after exempting NPCs within 40 m. Fix widened to
  the 150 m presentation range in the next build.
- `anim.arm.oscillation` magnitudes repeated bit-identically (176.91659545898438 deg),
  which is one boundary delta being compared against every later small step. The detector
  now keeps a per-arm previous step, resets the window on a boundary, and requires the
  previous step to be above the floor. Magnitude is emitted per arm.
- The 7 local-player snaps on 1218 are ordinary boundary/IK magnitudes (0.05-0.22 m over a
  0.05 m floor) except one 6.17 m rightLeg step at speed 20 m/s, which is a teleport or
  containment correction and needs a declared boundary marker rather than a pose fix.
- **Withdrawn claim:** the 80-unit vs 300-unit near-NPC comparison was not controlled
  (variable NPC set and player path per run: 42 / 162 / 136 over-budget samples for the
  same setting on generations 1218 / 1219 / 1220). The constant is kept at the neutral
  80 units and the before/after claim is not made.
- **Dense-crowd measurement (generation 1220, mode 44):** `npc_local` 1123 of 2288 step
  samples over budget, 1963 snaps; over-budget step p50 0.36 m/tick, p90 0.795 m, max
  2.43 m; arms 738 of 1123 parts. A 0.36 m limb step in 16.7 ms is 21 m/s. The leading
  mechanism is the arm aim solve rotating `(hand - shoulderPivot)` onto the camera
  direction, which flips ~180 deg when the hand crosses the pivot; that also explains the
  68-168 deg oscillation magnitudes at `target_error 0`. It is a hypothesis pending a
  correction-axis trace, not a proven fix.

1. Build the corrected oscillation accounting and 150 m NPC range, rerun, and record the
   oscillation magnitude distribution (visible versus numerical).
2. Attribute the single 6.17 m local-player leg step to a boundary event or fix its owner.
3. Add the NPC and remote scenario rows and mark the register rows PASS only with pinned
   evidence.
4. Mutation proof, wire `check-animation-regressions.py` into the publish step, and human
   acceptance.

