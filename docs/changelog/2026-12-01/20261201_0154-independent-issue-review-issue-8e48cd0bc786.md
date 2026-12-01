// 2026-12-01 01:54 UTC
/* purpose
* record one bounded independent issue-review activation
* append evidence/counterevidence/next-check review to issue-8e48cd0bc786
* append one measured process proposal to issue-91e3384b219b
* no source, build, close, run, or fix claim by this session
*/

# Independent bounded review of issue-8e48cd0bc786

- Wake ID: wake-0f68c4aea507
- Work session: work-2db9a5fadfdf
- Agent: issue-review-sweeper
- Focus: one read-only review of the floating Rocket Launcher explosion-mark issue: readiness, proof status, current build identity, and the latest surviving rocket journals
- Summary: Readiness still complete (`missing=[]`, ready=true, score 8, 1 active task, state `in_review`, no fix proven). Proof record `task-proof-9d05ae9ca4ff` is still self-contradictory (`status=runtime_proven` with `result=unproven`, empty `verified_utc`/`build_id`, `game_generation=0`, deleted journal). The world-only gate is present in the current generation-945 snapshot. A new surviving local run `20261130_072103` adds 5 exact `world_triangle` resolver marks on gen 937, but across all `logs/` there are still zero `impact_decal.spawn`, `impact_decal.render_submitted`, and `hitfx_trace` lines; tracing defaults off. The local actor-hit and open-air paths remain unproven. Appended issue review and one process proposal to `issue-91e3384b219b`. No source edit, build request, run, close, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-12-01T01:54Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents (`config/*`, `src/vehicles/*`, `docs/issues/*`, `docs/specs/*`, and many changelogs). This session edited no source or configuration, reverted nothing, and touched only the issue records through `agent-coord.py`, coordination state, and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

# Requested behavior

Run one bounded independent review of `issue-8e48cd0bc786`: inspect readiness/proof/linked artifacts/latest journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and the next discriminating check; then a short development-process review with one specific, measurable proposal to the best existing improvement issue (or state none). Do not edit source, build, close, or claim a fix.

# Specification alignment

- AGENTS.md gates 0b/0c/0d, 2, 3, 4: coordination begin/observe, observations separated from inference, no compiler/build/second dev-loop in a review wake.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: a build is not behavior proof; acceptance requires a pinned non-zero-generation journal.
- `docs/specs/dev-loop/agent-wake.md`: a woken agent is a bounded activation that checks proof state before ending.

# Exact implementation changes

None. No source, specification, or configuration change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md` | reviews 57/211/301/404/459/507/568/638 | new independent review (inconclusive) appended | durable independent review evidence | remove only appended review text |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` | existing review/suggestion history | one self-validating gated-proof process proposal appended | measured repeated process friction; refines existing 2026-11-29 trace-replay proposal | remove only appended suggestion |
| `.dev/agent-coord/brain.db` | no new review/suggestion | new issue review + suggestion | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-12-01/20261201_0154-independent-issue-review-issue-8e48cd0bc786.md` | absent | added | one final session changelog | delete file |

# Validation

- `python devscripts/agent-coord.py begin`, `sync`, `observe`, `issue readiness`, `proof status`, `proof list`, `issue review`, `issue suggest`, and `end`.
- Read-only artifact checks: `build/game/current.json`, `.dev/build-snapshots/game-dll-20261130T151925357803Z-01c57f/source/src/network/{server,multiplayer}-projectiles.cpp`, `src/effects/hit-effects.cpp`, `src/effects/effect-part.cpp`, `src/effects/effect-part-render.cpp`, `src/effects/hitfx-commands.cpp`, `src/combat/weapon-rocket-launcher.cpp`, `src/pobjects/persistent-physics.cpp`, `config/impact_decals.json`, and the 2026-11-28..2026-11-30 client/server journals via `rg` and a read-only Python parse. No build or run requested.

# Measured evidence

- Readiness: ready=true, score 8/8, missing=[], state in_review, 1 active task `rocket-impact-placement-proof`.
- Proof `task-proof-9d05ae9ca4ff` (task_proofs row id 39): status=runtime_proven, result=unproven, verified_utc="", build_id="", game_generation=0, run_id=20261121_000922; cited journal `logs/2026-11-21/...` does not exist. Not evidence.
- Current build: generation 945, status ok, code_hash `8bbc9da78979f6acab8509bffc913fb5971b70c6edc01accff6d7831d2625aca`, revision `2ef2a884...`, generated 2026-11-30T15:20:57Z, dll `game-g945.dll`; only `src/mapeditor/map-editor.cpp` changed.
- Gate in gen-945 snapshot: `server-projectiles.cpp:747` world-only `reserved[0]`; `multiplayer-projectiles.cpp:1299/1328/1334` `reserved[0] != 0`; `hasWorldImpactAnchor` at 2510-2514; `git blame` attributes line 747 to `d89884f64`.
- New surviving local sample: `20261130_072103` client-01 `events-0009.jsonl` has 5 `rocket.impact-mark.resolved`, all `impact_surface=world_triangle`, `mark_surface=static_world_triangle`, `mark_applied=true`, `nearest_world_surface_distance_m=-1.0`, `impact_position == mark_position` (e.g. `[19.492,-37.927,897.567]`, triangle 1475). Client artifact build 2026-11-30T06:53:14Z; latest DLL at its 07:21Z launch was gen 937 (inference from publish time).
- Across all `logs/`: 22 surviving `rocket.impact-mark.resolved`, all `world_triangle`; 0 `impact_decal.spawn`, 0 `impact_decal.render_submitted`, 0 `hitfx_trace`. Tracer default off (`hit-effects.cpp:34`).
- `config/impact_decals.json`: enabled=true, explosionMarks.enabled=true (run 072103 loaded fingerprint `6989:f3972049c898b0c9`).
- `brain_check.build_resource_gaps`: three completed `missing_build_resource_measurement` gaps (attempts d6a00f, 4a1dfc, 86bb58) for unavailable baseline/host-commit/journal-aligned metrics; global build-sampling gaps, not a decal-placement cause.

# Runtime evidence separation

- Source: current checkout and gen-945 snapshot inspection.
- Build evidence: none claimed; the cited runs use existing published gen-937 artifacts.
- Runtime evidence: 5 new local world-triangle mark resolutions are real, but they do not include spawn/render submission and never enabled hitfx tracing. Actor-hit and open-air mark behavior is unproven. No fix is proven.
- Human acceptance: none claimed.

# Regression review

- Regression entry appended: no. This is one bounded review plus one process proposal; no behavior change.
