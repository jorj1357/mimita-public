# Camera-dominant head and arm pose

- Task ID: issue-7c963343e9bf
- Session ID: work-9a8da70f12de
- Owner: animation-aim-camera-weight
- Focus: animations
- Summary: Applied a 99% world-camera-forward orientation correction to the head and both arms during ordinary idle and locomotion, including unarmed play, while preserving local shoulder and neck pivot translations.
- Status: Compiled in a published DLL; runtime behavior remains unverified.
- Date, time, timezone: 2026-12-06T01:55:00Z, UTC
- Branch: codex/creative-studio
- Base commit: 7a156d0a
- Final commit: 7a156d0a (uncommitted worktree)

# Pre-existing changes

- Exact status output for the two owned paths: ` M docs/specs/animations/animations.md`; ` M src/entities/player-animation.cpp`.
- Files not created or modified by this session: the shared checkout contains other agents' work; no repo-wide status is claimed here.

# Requested behavior

The user reports arm jitter when unarmed and requests that head and arms face camera-forward at a 99% camera / 1% procedural split while retaining shoulder, hip, and neck attachments. The user's verbatim report is preserved in context `ctx-035a8e128591` and issue `issue-7c963343e9bf`.

# Decision record (required for every source or config change)

## Change: camera-forward upper-body correction
- Problem and observed evidence: `src/entities/player-animation.cpp` adds sinusoidal idle arm rotation (`idleArmRotationDeg = 3`, `idleArmSpeed = 2`) and previously used 0.9 procedural camera weights for the unarmed arm/head layer. This explains a code-level source of visible idle sway; the actual user-reported jitter cause was not confirmed in a pinned runtime.
- Options considered:
  1. Change authored walk/idle clips only - rejected because omissions would leave uncovered the head, unarmed aim layer, or torso-relative rotation.
  2. Add a world-space camera correction to the existing arm/head owner and leave only 1% of the orientation to the procedural pose - chosen because it addresses both unarmed and armed locomotion and preserves the existing pose owner.
  3. Rotate the whole torso/root toward camera - rejected because scope would change locomotion orientation and move more than the requested joints.
- Why this option: compute the correction in world space after the procedural pose, apply it only to arm/head orientation, and restore local pivot translations.
- Falsifiable check: on a pinned visible run, `anim.pose.aim` must show residual head/arm angular error within 1% of the pre-correction error plus 0.25 degrees and pivot deltas at or below 0.001 m for unarmed idle, unarmed walking, and armed walking. The current attempt did not reach this check.
- Rollback: revert the camera-dominant pose section in `docs/specs/animations/animations.md` and the corresponding `ArmAimFollowState`, world-space aim, and diagnostic changes in `src/entities/player-animation.cpp`.

# Specification alignment

- Current specification paths: `docs/specs/animations/animations.md`; related weapon aim contract: `docs/specs/weapons/weapons.md`.
- Exact requirements: camera owns 99% of head/arm orientation, procedural pose contributes 1%, solve in world space, preserve shoulder and neck local pivot translations, keep hip attachment points unchanged.
- Why the change follows the specification: only head and arms receive the camera correction; the torso, hips, leg pose, exclusive action poses, death, and ragdoll overrides remain outside the new branch.
- Conflicts or decisions: physical barrel-to-screen aim correction and stationary leg target persistence are not proved or changed by this patch.

# Exact implementation changes

## File: `src/entities/player-animation.cpp`
- Lines/functions/headings: `ArmAimFollowState`; `rotationBetweenDirections`; `Player::updateProceduralAnimation`; `anim.pose.aim` event.
- Old content or behavior: ordinary arm/head aim used profile weights (0.9 by default); arms used a weapon-specific full weight only when a weapon was equipped; no absolute camera-facing head correction existed.
- New content or behavior: arms and head use a 0.99 camera pose weight with absolute world-space directional correction; residual procedural rotation is 0.01; the existing damped follow is retained; local matrix translation is restored after rotation; aim error and pivot-delta fields are emitted.
- Reason: remove most procedural swing from the camera-facing orientation without moving the joint pivots.
- Why unrelated behavior is preserved: torso weights and the gait/hip path are unchanged; exclusive clip selection still controls whether normal aim is allowed.

## File: `docs/specs/animations/animations.md`
- Lines/functions/headings: `Camera-dominant upper-body pose (2026-12-06)` and Decision log.
- Old content or behavior: no explicit 99/1 world-camera orientation contract for ordinary unarmed and armed motion.
- New content or behavior: records desired behavior, good/bad events, tolerances, and the decision rationale.
- Reason: make the user's 99/1 preference durable and measurable.
- Why unrelated behavior is preserved: existing attachment and action-pose contracts remain in force.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/entities/player-animation.cpp` | unarmed arm/head camera weights 0.9; no absolute head aim | 0.99 world-space camera correction, retained 0.01 procedural remainder, pivot translation restoration, diagnostics | match requested camera dominance | `git checkout -- src/entities/player-animation.cpp` |
| `docs/specs/animations/animations.md` | no camera-dominant 99/1 contract | added requirement and decision log | durable design record | `git checkout -- docs/specs/animations/animations.md` |

# Contract / ABI changes

- Contract: `anim.pose.aim` adds camera-facing angular error and joint pivot-delta fields.
- Version bump: none.
- Compatibility: additive event fields only.
- Reverse: remove the added event fields with the pose change.

# State / schema changes

- Domain: none.
- Old schema: none.
- New schema: none.
- Migration: none.
- Reverse: none.

# Deleted paths

- Path: none.
- Before: not applicable.
- Why: not applicable.
- Reverse: not applicable.

# Diagnostics

- Owner/category: existing `anim.pose.aim` structured animation event.
- Input: camera direction, procedural pose, damped follow state.
- Decision: camera weight is 0.99 when ordinary aim is allowed.
- Output: camera-to-head/arm error and local pivot translation delta.
- Failure or rejection reason: no `anim.pose.aim` records were present in the attempted isolated runs.
- Rate limiting: existing event policy; no separate logger added.

# Validation

- Focused validation: `git diff --check -- src/entities/player-animation.cpp docs/specs/animations/animations.md` passed.
- Build: `game-dll-20261206T014243224192Z-5e0a4e` published generation 1057. Its snapshot source SHA for `src/entities/player-animation.cpp` exactly matched the live SHA `264230261f0dacc9ff815974c05a8f8fa1f629e992f5da4cea124597200bc944`. The build compiled that TU in 12.728 s; total build was 22.187 s, link 1.375 s. The attempt belonged to another approved request; its `changed_paths` included this source but its build note did not identify this task. The task's own note was consumed by an earlier attempt that failed coherence validation.
- No-op retry: `game-dll-20261206T014329478190Z-dc58e7`, request `build-request-44884e982a45`, completed in 4.421 s with `compiled: 0`, `skipped: 729`; it did not compile this change.
- Runtime run `20261206_014545`: pinned game DLL generation 1057; failed readiness because the TDM test client did not connect to port 57494 after TURN candidate gathering and room registration failures; no `anim.pose.aim` event.
- Runtime run `20261206_015110`: pinned game DLL generation 1057, local test mode, map `funworld3`; failed because the client did not connect to port 24632; zero `anim.pose.aim` events.
- Runtime run `20261206_015514`: pinned game DLL generation 1057, Counter Strike on `dust2cyberiav4`; server reached `network.server.local-gameplay-ready`, but the test client did not connect to port 59207; zero `anim.pose.aim` events. Unverified proof task `task-proof-52aa65082862` tracks the missing visible runtime acceptance.
- Output files: `.dev/build-timings/game-dll-20261206T014243224192Z-5e0a4e.json`; `.dev/build-timings/game-dll-20261206T014329478190Z-dc58e7.json`; run journals under `logs/2026-12-06/20261206_014545/`, `logs/2026-12-06/20261206_015110/`, and `logs/2026-12-06/20261206_015514/`.

# Measured evidence

- Before values: no pinned baseline run was available; the 3 degree idle arm oscillation is a source setting, not a measured screen-space jitter value.
- After values: source compiled in 12.728 s; published DLL generation 1057; runtime aim errors and pivot deltas were not measured because the required event did not occur.
- Timestamps: build attempts at 2026-12-06T01:42:43Z and 2026-12-06T01:43:29Z.
- Tick/frame/network measurements: not valid for pose acceptance; isolated client/server connection failed.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: runtime behavior was not reached; the failed test-run startup is not evidence of an animation regression.
- Related regression paths: `docs/regressions/animations/pose-jitter-REG-2026-11-30.md`.

# Human acceptance

- Visual review: not completed.
- Gameplay review: not completed.
- Multiplayer review: not completed.
- Still unverified: user-visible pose stability, residual 1% motion, attachment invariance at runtime, physical barrel alignment, and stationary foot planting.

# Agent handoff context

- Owner: animation-aim-camera-weight
- Focus: complete runtime verification of the head/arm pose on a pinned, connected visible client.
- Files to check: `src/entities/player-animation.cpp`, `docs/specs/animations/animations.md`.
- What another agent should not redo: source patch is compiled in generation 1057; exact source hash is recorded above.
- Next exact step: determine why isolated dev-loop test clients fail to connect, then run unarmed idle/walk and armed walk on generation 1057 and inspect `anim.pose.aim`; do not claim visual acceptance from a build or failed startup.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `7a156d0a` / `7a156d0a`.
- Git status: target files are modified in the shared worktree; no commit was made.
- Diff stat: two owned files changed; no unrelated files are attributed to this session.
- Build identity: actual compile attempt `game-dll-20261206T014243224192Z-5e0a4e`; later no-op request attempt `game-dll-20261206T014329478190Z-dc58e7`.
- Generation: 1057.
- Artifact: `build/game/generation-1057/game-g1057.dll`, SHA-256 `3074a5c3bf5d4c7c991587a42047609e858f5789516120ba8750878a0a8c63ae`.
- Journal path: `logs/2026-12-06/20261206_015514/client-01/events.jsonl` (no aim event; see all three run directories above).
- Session ID: work-9a8da70f12de.

# How to reverse

- Uncommitted source file: `git checkout -- src/entities/player-animation.cpp`
- Deleted file: none.
- Committed change: no commit created.
- Generated file: rebuild through root dev-loop if reverting DLL behavior.
- ABI/state/schema change: none.
- Reverse only these two paths; preserve other agents' work.

# Related feature record

- Feature path: `docs/specs/animations/animations.md`


