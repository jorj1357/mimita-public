# Animation regressions

Domain regression index. Each linked record owns its chronology and evidence.

Entries: 1

This domain was missing an index while `pose-jitter-REG-2026-11-30.md` already
existed. The index is also the durable place for the animation smoothness
scenario/assertion IDs required by `issue-7c963343e9bf`: a row may only claim PASS
with a pinned run identity and journal evidence, and an unrun or unsampled row is
NOT TESTED.

---

## Evidence-backed recurring problems and fixes

| Recurring pattern | Evidence-backed response |
|---|---|
| A pose visibly steps although the authored behavior intends a continuous blend. | Identify the first divergent stage per actor class with `anim.pose.tick_pair` and `anim.pose.step.check` before tuning; a missing sample is NOT TESTED, not a zero-violation pass. |
| An arm "jitters" while the camera is still. | Require `anim.arm.oscillation`/`anim.arm.snap`/`anim.arm.target_stale` samples for the same actor and tick; damping must not hide a stale target. |
| A remote or NPC limb trails or snaps relative to its root. | Compare the root render tick and the limb pose tick on the same actor; the declared presentation stride is the only allowed lag. |
| A jitter report is "fixed" by a green build. | Build success proves compilation only. The row needs a pinned artifact, a journal sample, and (for visible behavior) human acceptance. |

---

## Scenario and assertion register (issue-7c963343e9bf)

Status vocabulary: NOT TESTED, FAIL, PASS. Only PASS may be reported as a guarded
behavior, and only with the pinned run identity in this table.

| Assertion ID | Scenario | Actor / action row | Required events | Status |
|---|---|---|---|---|
| A-POSE-STEP-PRESENT | `animation_pose_smoothness_walk_v1` | local predicted player / walk-stop-reverse-strafe | `anim.pose.step.check` | NOT TESTED |
| A-POSE-INTERP-PRESENT | `animation_pose_smoothness_walk_v1` | local predicted player | `anim.pose.interpolation.sampled` | NOT TESTED |
| A-POSE-TICKPAIR-PRESENT | `animation_pose_smoothness_walk_v1` | local predicted player | `anim.pose.tick_pair` | NOT TESTED |
| A-ARM-FOLLOW-PRESENT | `animation_pose_smoothness_walk_v1` | local predicted player | `anim.pose.aim` | NOT TESTED |
| A-ARM-OSC-ABSENT | `animation_pose_smoothness_walk_v1` | local predicted player | `anim.arm.oscillation` absent | NOT TESTED |
| A-NPC-TICKPAIR-WITHIN-STRIDE | none yet | locally simulated NPC / idle and walk | `anim.pose.tick_pair` on `npc_local` | NOT TESTED |
| A-REMOTE-TICKPAIR-WITHIN-STRIDE | none yet | remote human and replicated NPC | `anim.pose.tick_pair` on `remote_human`/`npc_remote` | NOT TESTED |
| A-ARMED-WALK-AIM-STABLE | none yet | local player, Juggernaut heavy shotgun | `anim.pose.aim`, `anim.arm.oscillation` absent | NOT TESTED |

Evaluator fixtures for these assertions live in
`devscripts/quality/test_animation_pose_assertions.py` (positive and negative cases
for missing event, reordered event, wrong actor identity, setup-only sample, exact
boundary, and an absent detector that must not be read as a pass). Fixture proof is
not runtime proof.

## Gold record (2026-12-14, generation 1233)

Accepted by the user in chat on 2026-12-14 ("its seems good", "much better"), with two
gaps they reported explicitly. Pinned: generation 1233
(`build/game/generation-1233/game-g1233.dll`), suite
`devscripts/scenarios/suites/animation_gold_baseline_v1.json`, baseline
`devscripts/scenarios/baselines/animation_gold_g1233.json`.

| What is accepted | Evidence (generation 1233) |
|---|---|
| The local camera advances on rendered frames, not the fixed tick | `animation_camera_continuity_v1` PASS (run `20261214_022046`); distinct camera positions median 109, max 403, many windows at ratio 1.000, versus 55-61 before |
| The applied absolute-arm correction stays inside its per-tick budget | `animation_arm_rate_bound_v1` PASS (run `20261214_022447`); `anim.arm.snap` absent, arm step p50 6.42, max 11.71 on the walk run |

Known gaps, recorded so the gold bar is not over-read:

- Arms can still point up at random occasionally. That is a **target** defect: the clamp
  bounds how fast the arm moves, not where it points.
- NPCs can hold an arm backward sometimes; server-side `anim.arm.oscillation` was still 4
  events on run `20261214_022123`.
- Mid and far actor limb cadence is intentionally below 60 Hz (2026-12-13 decision).
- Local-player snaps on a combat workload (48 events in the live session) have not been
  re-measured since the camera fix.

The gate is honest about all of this: on generation 1233 it reports PASS for the camera and
arm-bound rows, NOT TESTED for the NPC rows that have no report, and FAIL for the walk
scenario's oscillation assertion.

## Measured baselines (never edit old rows; append)

| Generation | Run | Local player | Locally simulated NPC | Remote/replica | Verdict source |
|---|---|---|---|---|---|
| 1215 | `20261213_222404` | clean interpolation, 34 step samples | no step samples (NOT TESTED) | previous pose frozen, 342 suspect samples | `logs/2026-12-13/20261213_222404/` |
| 1216 | `20261213_223940` | clean, 33 step samples, 0 overflow | no step samples (NOT TESTED) | previous pose frozen, 342 suspect | `logs/2026-12-13/20261213_223940/` |
| 1217 | `20261213_224525` | clean, 33 step samples | 89 over-budget steps, 215 snaps | 84 suspect (spawn frames) | `logs/2026-12-13/20261213_224525/` |
| 1218 | `20261213_225628` | 7 boundary snaps, no step overflow | 42 over-budget steps, 92 snaps | tick-pair mismatch 0 | `logs/2026-12-13/20261213_225628/` |
| 1219 | `20261213_231829` | 5 boundary snaps | **162 over-budget steps, 286 snaps** (regression from widening the near radius to 150 m) | tick-pair mismatch 0 | `logs/2026-12-13/20261213_231829/` |

| 1220 | `20261213_232406` walk / `20261213_232449` NPC horde | 5 / 34 boundary snaps, 0 step overflow | **FAIL**: 136 over-budget steps (walk run, confounded) and 1123 of 2288 in the dense horde run - arms 2:1 over legs, p50 0.36 m/tick | tick-pair mismatch 0 | `logs/2026-12-13/20261213_232406/`, `.../20261213_232449/` |

No row may be marked PASS from these runs: the local row is clean but short, the NPC row
still shows over-budget limb steps, and the remote/armed rows are not covered by the
current scenario. The honest state is FAIL or NOT TESTED per row.

---

## Entry 1 — Pose jitter between client and server

- Recorded: 2026-11-30
- Status: OPEN INVESTIGATION — the diagnosis contract exists, the required
  `anim.pose.*`/`anim.arm.*` emitters were absent at HEAD until 2026-12-13, no
  pinned passing run exists
- Summary: Walking pose steps between the interpolated client root and the
  server's per-tick pose; the `>8 m` previous-pose fallback was observed firing.
  The record owns the chronology and the contract reference.
- Detail: [pose-jitter-REG-2026-11-30.md](pose-jitter-REG-2026-11-30.md)
- Related issue: `issue-1510df0047db`; parent `issue-7c963343e9bf`
- Owner map: `docs/investigations/2026-12-13-animation-pose-event-owner-map.md`
