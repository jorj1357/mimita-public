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

## Remaining work

1. Confirm the published DLL generation contains all five edited sources; otherwise let
   the next batch pick them up.
2. Add the evaluator fixtures (missing event, reordered event, wrong actor/tick/action
   id, setup-only sample, boundary value, absent detector) and an
   `animation_smoothness_v1` scenario suite.
3. Run a pinned baseline for local predicted player, local NPC, and remote actor; record
   the first divergent stage per class.
4. Only then fix the first proven owner, with before/after distributions.
