// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Rocket League playtest ball trace

# Task

- Task ID: session-52e062e2a1a3
- Session ID: session-52e062e2a1a3
- Owner: rl-playtest-20261204
- Focus: Rocket League edge rest, dodge/cancel, wall grip, powerslide, and client ball prediction
- Summary: Recorded the creator follow-up playtest and traced the client-predicted ball and stale-snapshot ghost cue. No source changes or builds.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-04T06:09:00Z
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: baaca254c39fe8ff3554437c9358c6c48c7f70c3
- Final commit: baaca254c39fe8ff3554437c9358c6c48c7f70c3

# Pre-existing changes

- Exact status output: broad `git status --short` failed because Git could not enter `external/libjuice` (Permission denied). A path-scoped `git status --short --ignore-submodules=all -- docs/specs/vehicles/rocketsim-parity.md` reported `M`; this pre-existing edit was not changed by this session. The changelog helper's `(clean)` status is therefore incomplete.
- Files not created or modified by this session: no source, config, or build files were changed. `src/physics/physical-entity.cpp`, `src/network/multiplayer-physical-entities.cpp`, `src/vehicles/vehicle-system.cpp`, and `docs/specs/vehicles/rocketsim-parity.md` were read only (the spec already had a pre-existing modification).

# Requested behavior

The creator reports that wheel-first landings improved, but the car still
rests on a chassis edge; dodge rotation remains too slow while cancel feels too
abrupt; wall grip and powerslide turning radius remain insufficient; and the
ball is still choppy/ghosting and cannot be dribbled on the car roof. The
creator requests continuous client prediction. The exact verbatim report is
preserved as context `ctx-46837645ee58` and in issue `issue-9a83c12db29a`.

# Specification alignment

- Current specification paths: `docs/specs/vehicles/rocket-league-recovery-plan.md`; `docs/specs/vehicles/rl-freeplay-1to1.md` §§12a, 14-15; `docs/specs/vehicles/rocketsim-parity.md` decision log.
- Exact requirements: one behavior at a time; server-authoritative ball with 120 Hz client prediction; no visible client/server divergence during single-client freeplay; roof dribble stability; no edge/corner resting; creator drives the visible candidate before human acceptance.
- Why the change follows the specification: the new report was appended to the existing freeplay issue. The existing contract already requires continuous local ball simulation and server authority, so the report is a failure-to-acceptance signal, not a request to make the client sole authority.
- Conflicts or decisions: no new constants or authority changes were adopted. “Faster”, “too quick”, “medium-ish speed”, and “100% smooth” lack numeric limits. `vehicle_cancel` damping and the steering/adhesion values remain unverified by this report and need a visible route before retuning.

# Exact implementation changes

## Issue records

- `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md`: appended the exact playtest quote, linked context `ctx-46837645ee58`, and added a source-trace proposal. The source trace identifies two hypotheses: per-snapshot 20% velocity/angular correction can bend the locally simulated trajectory, and the explicit ghost cue fires after 250 ms without a ball snapshot. Neither is established as the visible cause.
- `docs/issues/build-friction/20261204-wait-over-budget-game-dll-build-at-game-build-issue-627a6399be06.md`: appended a bounded resource observation. Dev-loop status had reported 3 jobs, 100% CPU, 2587.2 MB; a later 3.18 s sample at 12 logical CPUs found only `pwsh` PID 31032 at 0.10% whole-machine CPU. Timing/process attribution for the earlier status is unknown; it does not explain the generation-1026 build wait.
- No source/spec/config behavior changed. This preserves the active implementation and records the gap for the owner to reproduce.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` | Existing creator report and investigation | New quote, linked context, source hypotheses, evidence limits | Keep the new report on its existing issue | Append-only; amend with later evidence, do not erase the quote |
| `docs/issues/build-friction/20261204-wait-over-budget-game-dll-build-at-game-build-issue-627a6399be06.md` | Existing generation-1026 build-wait report | Resource observation with measured follow-up and unknowns | Record transient pressure without causal overclaim | Append-only; supersede with a matched resource sample |
| `docs/changelog/2026-12-04/20261204_060900-rocket-league-playtest-ball-trace.md` | Not present | This session record | Required repository-session record | Remove only if correcting a duplicate session record |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: not applicable.

# State / schema changes

- Domain: none.
- Old schema: unchanged.
- New schema: none.
- Migration: none.
- Reverse: not applicable.

# Deleted paths

- Path: none.
- Before: no paths deleted.
- Why: not applicable.
- Reverse: not applicable.

# Diagnostics

- Owner/category: ball snapshot reconciliation (`src/network/multiplayer-physical-entities.cpp`) and ball rendering (`src/physics/physical-entity.cpp`).
- Input: `arena-ball` server snapshots and local predicted physical state.
- Decision: client already predicts at 120 Hz; snapshot correction remains active; explicit stale-stream cue is separate from the local physics render interpolation.
- Output: every snapshot updates `lastNetworkPoseMs`; non-reset updates blend velocity and angular velocity by 0.20; the visible ghost sound/effect is triggered after >250 ms of snapshot staleness.
- Failure or rejection reason: the current candidate journals did not contain ball contact, soft-correction, or hard-resync events, so the report's jitter/ghost route is not diagnosed.
- Rate limiting: soft-correction diagnostic is emitted at most every 500 ms when position error exceeds 0.25 m; hard-resync diagnostic at most every 1 s. The visible stale ghost FX is separately rate-limited to 500 ms.

# Validation

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md` reviewed; unclear tuning bounds remain unresolved. `docs/workflows/runtime-scenario-validation.md` and `docs/workflows/issue-intake-and-triage.md` followed. `git diff --check --ignore-submodules=all` reported trailing whitespace in existing blank `Run:` fields in the issue history at lines 116, 146, 158, 170, 188, 268, 338, and 362; these older entries were left untouched.
- Tests and exact commands: no tests requested or run. Read-only search: `rg -n "arena.ball.contact|arena-ball|serverSimulated|clientPredicted|positionError|position-error|reconcil|predict.*ball|ball.*predict" src/network/multiplayer-physical-entities.cpp src/physics/physical-entity.cpp src/network/vehicle-networking.cpp docs/specs/vehicles/rl-freeplay-1to1.md docs/specs/vehicles/rocketsim-parity.md`; direct source reads around `multiplayer-physical-entities.cpp:199,361` and `physical-entity.cpp:1890,2301,3293`.
- Build status: no build requested or started. Generation 1026 is published, but the EXE runtime identity in dev-loop status is stale; no new artifact was activated.
- Runtime or hot-reload evidence: `python devscripts/evidence-watch.py list --json` returned no processes. Candidate run `20261204_053022` is an agent-launched `parallel_agent_test`, gen 1026, `rl_arena`; it is not creator acceptance. `rg -n -m 1 '"event":"(arena\.ball\.contact|arena\.ball\.soft_correct|arena\.ball\.hard_resync)"' logs/2026-12-04/20261204_053022/client-01/events-0006.jsonl logs/2026-12-04/20261204_053022/client-01/events.jsonl logs/2026-12-04/20261204_053022/server-01/events.jsonl` returned no matches. No landing/dodge/wall/powerslide case was proven.
- Output files: issue `issue-9a83c12db29a`; issue `issue-627a6399be06`; this changelog.

# Measured evidence

- Before values: creator's qualitative report; no fresh pinned human-play baseline.
- After values: no behavior change or new runtime measurement.
- Timestamps: candidate run created `2026-12-04T05:30:22.245Z`, generation 1026; follow-up process sample `2026-12-04T06:00:41.396Z` to `06:00:44.580Z` UTC, 3.18 s, 12 logical CPUs.
- Tick/frame/network measurements: saved `arena.ball.state` rows showed the ball sleeping at `(0,0,0.9125)` with near-zero velocity; no contact or reconciliation event was found in the candidate journals. This run did not reproduce roof dribbling.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: the creator reports a current visible failure, but no current human-driven route or matching bad event was available to confirm a regression.
- Related regression paths: none added.

# Human acceptance

- Visual review: not performed; no game process was running.
- Gameplay review: not performed by this session; latest run was agent-launched and did not cover the reported actions.
- Multiplayer review: not performed.
- Still unverified: edge rest, dodge speed/cancel curve, wall adhesion, powerslide U-turn, ball snapshot cadence/correction, roof dribble, and whether the ghost cue or a predicted-hit mismatch is what the creator sees.

# Agent handoff context

- Owner: rl-playtest-20261204
- Focus: Rocket League edge rest, dodge/cancel, wall grip, powerslide, and client ball prediction
- Files to check: `src/network/multiplayer-physical-entities.cpp`, `src/physics/physical-entity.cpp`, `docs/specs/vehicles/rl-freeplay-1to1.md`, `docs/specs/vehicles/rocketsim-parity.md`.
- What another agent should not redo: continuous ball prediction already exists; do not switch to client-only authority or infer a fix from the idle-ball run.
- Next exact step: on a creator-driven visible generation-1026 freeplay run, reproduce roof dribbling and capture snapshot age, local/server ball position and velocity error, correction events, and ghost-FX state at the same time; then choose one car-handling route for the next tuning slice.

# Automatic evidence

- Branch/base/final: checkpoint/one-checkout-condensation-20261111 / baaca254c39fe8ff3554437c9358c6c48c7f70c3 / baaca254c39fe8ff3554437c9358c6c48c7f70c3
- Git status: broad status was blocked by the `external/libjuice` permission error; path-scoped status showed the Rocket League issue modified, this changelog new, and the build-friction issue file untracked (it existed before this session).
- Diff stat: not reliable because the helper suppressed the nested-submodule Git error; no source files were changed.
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-03T23:03:43.407242Z", "latest_successful_build_id": "2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f", "latest_successful_source_generation": 12}, "game_current": {"build_mode": "debug", "code_hash": "a7adc4d2f037d57b7b19d1025ccb06ea72910889df6313db91321b11411c1e51", "dll": "build\\game\\generation-1026\\game-g1026.dll", "generation": 1026, "revision": "27d60093448b7682154792e62e93b9b03e63d3c3a5f98ef3c2e400401a0557ca", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1026\\game-g1026.dll", "generation": 1026, "published_utc": "2026-12-04T05:28:41.272Z", "revision": "27d60093448b7682154792e62e93b9b03e63d3c3a5f98ef3c2e400401a0557ca", "status": "ready"}, "progress": {"compiled": 3, "elapsed_s": 76.488, "phase": "build_complete", "result": "success", "skipped": 84, "updated_utc": "2026-12-03T23:03:38.558Z"}}
- Generation: 1026
- Artifact: build\game\generation-1026\game-g1026.dll
- Journal path: C:\mimita-v9\logs\2026-12-04\20261204_053022\client-01\events.jsonl
- Session ID: session-52e062e2a1a3

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: no feature record changed.

## Captured git state

```text
git status --short failed: unable to chdir into external/libjuice (Permission denied). Path-scoped status showed a pre-existing modification to docs/specs/vehicles/rocketsim-parity.md.
```

## Captured diff stat

```text
Not reliable: `git diff --stat` did not complete because the nested submodule could not be entered.
```

## Captured changed paths

```text
Not reliable: `git diff --name-status` did not complete because the nested submodule could not be entered.
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-03T23:03:43.407242Z",
    "latest_successful_build_id": "2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f",
    "latest_successful_source_generation": 12
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "a7adc4d2f037d57b7b19d1025ccb06ea72910889df6313db91321b11411c1e51",
    "dll": "build\\game\\generation-1026\\game-g1026.dll",
    "generation": 1026,
    "revision": "27d60093448b7682154792e62e93b9b03e63d3c3a5f98ef3c2e400401a0557ca",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1026\\game-g1026.dll",
    "generation": 1026,
    "published_utc": "2026-12-04T05:28:41.272Z",
    "revision": "27d60093448b7682154792e62e93b9b03e63d3c3a5f98ef3c2e400401a0557ca",
    "status": "ready"
  },
  "progress": {
    "compiled": 3,
    "elapsed_s": 76.488,
    "phase": "build_complete",
    "result": "success",
    "skipped": 84,
    "updated_utc": "2026-12-03T23:03:38.558Z"
  }
}
```
