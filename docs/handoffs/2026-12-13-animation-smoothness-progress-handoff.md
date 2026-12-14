# Animation smoothness — progress and continuation handoff

- **Date:** 2026-12-13 (UTC)
- **Issue:** `issue-7c963343e9bf` (parent), related `issue-1510df0047db`
- **Agent:** `animation-smoothness-impl`
- **Checkout:** `C:\mimita-v9`, branch `codex/creative-studio`
- **Purpose:** Let the next activation continue steps 3–5 of the agreed plan
  (fix proven owners, regressions, auto-gate) without re-deriving anything.

## Where the work stands

| Step | State |
|---|---|
| 1. Publish a generation with the diagnostics | **DONE** — generations 1215→1218 contain all diagnostic modules (verified by searching the DLL binary, not the manifest) |
| 2. Baseline per actor class | **DONE for local + replica + replicated NPC; partial for local NPC** |
| 3. Fix proven owners | **IN PROGRESS** — replica pose tick fixed (1217), NPC stride exemption widened (pending build) |
| 4. Regression + mutation proof | NOT STARTED (scenario + register exist; no mutation run) |
| 5. Auto-gate | Spec + manifest + fail-closed checker exist; dev-loop call site NOT wired |

## Proven causes and fixes

1. **Replicated actors had no advancing pose tick.** `Player::updateModelWorldTransforms`
   captures `previousWorldTransform` only when `movementSimulationTick` changes, and
   replicas never advanced it. Measured: 342 samples of `anim.pose.previous_stale` with
   ~1190 m steps on generation 1216. Fix landed in `updateRenderedReplica`
   (`src/network/multiplayer-interpolation.cpp`): `player.movementSimulationTick =
   render.serverTick` before the pose update.
2. **Locally simulated NPCs stepped over budget.** `src/npc/npc.cpp:4370-4377` advanced a
   non-targeted NPC pose every second tick (global stride + 4 ms budget) while the root
   moved every tick. Measured 89 over-budget steps and 215 snaps on generation 1217.
   Fix: exempt NPCs within `kNpcNearAnimationDistanceUnits` of the target player from the
   stride (40 m landed on 1218; widened to 150 m in the pending build), keeping the 4 ms
   budget for the rest.
3. **Two detector accounting defects (mine, not the game):** tick-pair lag was measured
   before the pose update (one stride high) and the arm oscillation comparison reused a
   single boundary delta forever (identical 176.9° magnitudes). Both corrected; tick-pair
   mismatch is now 0 on 1218.

## Measured evidence (append-only detail lives in the issue)

| Generation | Run | Key numbers |
|---|---|---|
| 1215 | `20261213_222404` | interpolation healthy; 358 snaps dominated by unset previous poses |
| 1216 | `20261213_223940` | previous_stale 386; snap 89; arm.snap 0; oscillation 2 |
| 1217 | `20261213_224525` | npc_local 89 over-budget steps / 215 snaps; previous_stale 106; mismatch 683 |
| 1218 | `20261213_225628` | mismatch **0**; npc_local 42/92; local player 7 boundary snaps only |
| 1219 | `20261213_231829` | mismatch 0; **npc_local regressed to 162/286** when the near radius was widened to 150 m, so it was reverted to 40 m |

Journals: `logs/2026-12-13/<run_id>/client-01/events.jsonl`.

## Generation 1226: pose-relative metric result

Run `20261214_001433`, horde mode 44, generation 1226.

- Of 2280 `npc_local` step samples, 750 exceed budget; only **34 of 750** are
  root-dominant (`root_step_m > pose step`). Root displacement was the cause of the
  earlier 1225 picture, but it is not the whole story.
- Pose-relative over-budget samples: `max_step_m` p50 0.271, p90 0.596, max 1.637;
  `implied_rotation_deg` p50 44.6, p90 116, max 180; parts: arms 506 of 750, legs 200,
  head 44.
- Worst case: a **standing** NPC (speed 0.35 m/s, `root_step_m` 0) whose arm node moved
  0.399 m in one tick, implying ~72 deg at a 0.34 m lever. That is a real fast arm
  rotation, not measurement noise and not root motion.
- Metric caveat: the linear floor `max(0.05 m, ...)` equals only ~8 deg at a 0.34 m limb
  lever, so slow-moving actors inflate the count. The spec already defines an angular
  budget for arm aim (`max(5 deg, camera_step + shoulder_step + 5)`); the limb step row
  should be judged angularly, while the root keeps a linear budget.

Next (in order):
1. Add the angular verdict for limb parts: judge `implied_rotation_deg` against the
   existing spec angular budget and keep `root_step_m` linear and separate. Do not invent
   a new threshold; reuse `max(5 deg, ...)` from the arm aim contract.
2. Attribute the standing-NPC 30-72 deg/tick arm rotations: emit whether the actor
   acquired/lost aim data or changed facing on that tick (boundary) versus a steady-state
   flip. That decides between a boundary exemption and a real aim bug.
3. Then re-measure; only a remaining steady-state angular violation justifies a pose fix.

## Latest state (2026-12-14 ~01:10Z)

**Confirmed: the local camera was the 60 Hz staircase.** camera.render.step_probe
(generation 1230, run 20261214_005450) reported 55-61 distinct camera positions per
second in every moving window while rendering 62-316 frames. The pose interpolates with
animationRenderAlpha(); the camera anchor (player.pos) never did. This is the literal
"tick 1, then tick 2" the user reported, and it also explains why the authored mace
(camera-space viewmodel) looks smooth.

**Fix written, publishing in progress:** a presentation-only interpolated camera anchor
(previous tick to current at the pose alpha, 8-unit teleport guard) in
src/engine/engine-tick-camera.cpp via localCameraAnchor(player), used at the four anchor
sites. It compiled in attempt 91fec8, which then failed on another agent's
src/vehicles/vehicle-system.cpp; the follow-up attempt was a no_op because the object was
already cached, so a comment change was made to force recompile and publish
(build-request-b6d7d40a1dfe). Acceptance: distinct_positions per second rises well above
60 while moving.

**Arm clamp measured good** (generation 1230): anim.arm.solve.trace step_deg p50 6.37,
max 10.9 (was 34-79); anim.arm.oscillation 1 (was 11-19); local snaps 4 in the walk run vs
48 in the live combat session. The applied absolute-arm correction change per tick is
clamped to max(5 deg, camera_step + 5 deg) for both armed and unarmed arms.

**Ragdoll:** the corpse freeze root cause (newest-N solver window) is fixed in generation
1227 by a rotating window, plus ragdoll.corpse.starved telemetry. The regression checker
exists (ragdoll_corpse_fairness_v1 + config/coverage/ragdoll-regression-gate.json) and
fails closed, but the synthetic kill path is unproven: horde mode 44 is melee, and
agent.shoot produces no attack there. Next: use agent.melee to build a corpse pile of 8 or
more (the assertion already requires 8 so it cannot pass vacuously).

**Still open:** local-player snaps on a combat workload (48 events) need re-measurement
after the camera fix; ragdoll corpse-pile validation; gate wiring into publish; mutation
proof; Gate 2 visual acceptance.

## Open items for the next activation

0. **The 80-vs-300 unit comparison was confounded** (variable NPC set and player path per
   run: 42 / 162 / 136 over-budget samples for the same setting). The claim is withdrawn;
   80 units is kept as the neutral pre-existing radius. Do not treat cross-run deltas on
   this scenario as before/after evidence without a fixed NPC set and path.
0b. **The pivot-crossing hypothesis was FALSIFIED on generation 1221** (run
   `20261213_234003`). `anim.arm.solve.trace` shows `step_deg == expected_step_deg` on
   every sample, `aim_dir_delta_deg` 0.09-0.94 deg (camera still), yet
   `target_jump_deg` up to 57.7 deg — the full correction moves because it is solved
   against `restQuat`/`currentDir`, which follow the gait clip every tick.
   World-space evidence: 1079 over-budget `npc_local` steps across 77 actors, all at
   `pose_tick > 60`, arms 631 of 1079, p50 0.33 m/tick (~16 deg at a 1.27 m lever).
   **Consequence:** `anim.arm.snap`/`anim.arm.oscillation` measure the local clip-relative
   correction and are basis-dependent; the world-space `anim.pose.step.check` is the
   trustworthy arm metric until a world-direction witness is added.
   **Fix FALSIFIED and reverted** (generation 1223, run `20261213_234832`): steering a
   world-space arm direction and then solving to it made the row worse — over-budget
   `npc_local` 1079 -> 1488, arm samples 631 -> 900, `anim.arm.oscillation` 1 -> 19,
   `current_to_target_deg` max 34.3 -> 79.1. Source is reverted
   (build-request-0b961e42dc60); the `anim.arm.solve.trace` diagnostic is kept.
   Three arm hypotheses are now falsified by measurement: pivot crossing, clip-basis
   re-derivation as a fix, world-space steer.
0c. **Next discriminators for the arm row (do these before any further aim change):**
   (a) emit the part node name, the lever length from the pivot, and the rotation implied
   by the measured step, to test whether a distal arm node simply amplifies a small
   rotation so the step budget formula is wrong for arms; (b) test whether the aim
   correction is applied after the per-tick previous-pose capture, so the measured step
   includes an intra-tick change. Both are cheap and decide whether the arm row is a real
   visual defect or a measurement/budget defect.

1. **Pending build** (build note `345d4ca0c0ea`): corrected arm-oscillation accounting
   (per-arm previous step, boundary reset, magnitude emitted per arm) and the 150 m NPC
   exemption. Build request `build-request-f3ef2a3049d4` returned `ask` because
   `physics-parity-impl`'s activation record sat at phase `received` with no lease, run,
   or build; the Mode 3 batch should absorb the saved inputs. Verify with
   `build/game/current.json` and rerun the scenario.
2. **Attribute the 6.17 m local-player rightLeg step** at tick 704 (speed 20 m/s): it is a
   teleport/containment correction, so either declare the boundary event or fix the owner.
3. **Locally simulated NPC row**: after the 150 m exemption, re-measure; if overflow
   remains, check whether `animateNpc` still skips due to the 4 ms budget and record it.
4. **Add scenario rows** for local NPC (mode 44) and remote (second client) and mark
   register rows PASS only with pinned evidence.
5. **Mutation proof**: disable render interpolation or the arm gate for one build and
   require the matching game-level assertion to fail, then restore.
6. **Wire the gate**: `devscripts/check-animation-regressions.py --generation <N>` into the
   dev-loop publish step (recommended in
   `docs/specs/dev-loop/animation-regression-auto-gate.md`), emitting `gate.blocked`.
7. **Human acceptance (Gate 2)**: show the pinned candidate for local walk/aim, idle feet,
   NPC and remote motion, centered Juggernaut aim.

## File ownership in this session

- Edited and leased: `src/entities/player.cpp`, `src/entities/player-render.cpp`,
  `src/entities/player-animation.cpp`, `src/network/multiplayer-interpolation.cpp`,
  `src/npc/npc.cpp`, `src/physics/physics-mini.cpp`.
- Added: `docs/investigations/2026-12-13-animation-pose-event-owner-map.md`,
  `docs/specs/dev-loop/animation-regression-auto-gate.md`,
  `config/coverage/animation-regression-gate.json`,
  `devscripts/check-animation-regressions.py`,
  `devscripts/quality/test_animation_pose_assertions.py`,
  `devscripts/scenarios/animation_pose_smoothness_walk_v1.json`,
  `docs/regressions/animations/README.md`, plus the changelog
  `docs/changelog/2026-12-13/20261213_2005-animation-pose-diagnostics.md`.
- The shared tree is busy: other agents commit and build the same files. Re-verify current
  content before editing; do not revert another agent's changes.

## Honest limits

No row is accepted as smooth. The local row looks clean on a ~40 s walk window only; the
NPC row still shows over-budget limb steps; remote and armed walking-aim rows are not
covered by a scenario yet; and there is no mutation proof or human acceptance.
