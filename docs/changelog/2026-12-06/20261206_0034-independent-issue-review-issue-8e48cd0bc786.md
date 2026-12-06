# issue-8e48cd0bc786 Independent Issue Review

# Task

- Task ID: bounded independent review issue-8e48cd0bc786 (wake-28ed3783af5a)
- Owner: issue-review-sweeper
- Focus: Rocket Launcher explosion marks float away from world surfaces; readiness/proof status, gate containment in the current build, newest relevant journals, and whether tracing was ever enabled
- Summary: Verified readiness and proof state, checked the generation-1053 build snapshot for the world-only gate and trace gates, and read the newest rocket-terminal journal. Appended one review (verdict `inconclusive`, review id 882), recorded three new build-resource gap_keys plus a duplicate-race reconciliation on issue-b9edd402e658, and one measurable proof-workflow proposal on issue-91e3384b219b. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-06T00:25-00:34Z

# Pre-existing changes

- The shared checkout contains one uncommitted edit not made by this session: `src/effects/effect-part-render.cpp` adds perf instrumentation (`#include "perf/perf-spike.h"`, `MIMITA_PERF_SCOPE` for `EffectPartSystem::Render` and `Decals`). It does not change decal placement, config, the world-only gate, or the trace gate. This session edited no source and reverted nothing.
- Files created by this session: this changelog and append-only issue records written through `agent-coord.py issue review` / `issue suggest`.

# Requested behavior

- Complete one bounded independent review of issue-8e48cd0bc786 starting from issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append observed facts, inference/uncertainty, contrary evidence, and one next discriminating check. Then do a short process review and, if evidence supports it, append one measurable proposal to the best existing improvement issue. Do not edit source, build, close, or claim a fix.

# Findings

- Readiness: ready=true, score 10/10, missing=[], state=in_review, 1 active task `rocket-impact-placement-proof`. No fix is proven.
- Proof record `task-proof-9d05ae9ca4ff` (task_proofs row id 39) remains self-contradictory: status=runtime_proven, result=unproven, verified_utc="", build_id="", game_generation=0, run_id=20261121_000922, journal `logs/2026-11-21/20261121_000922/client-01/events.jsonl`. `Test-Path logs/2026-11-21` is False; the cited journal cannot exist. It is not evidence.
- Current build: generation 1053, status ok, code_hash `aaae1fcc...`, generated 2026-12-06T00:18:56Z (change `src/vehicles/vehicle-system.cpp`). The world-only gate is present in snapshot `.dev/build-snapshots/game-dll-20261206T001826582264Z-b76936/source`: server-projectiles.cpp:748 `reserved[0]=world?1:0`; multiplayer-projectiles.cpp:1330/1359/1365 `event->reserved[0] != 0`; `hasWorldImpactAnchor` 2559-2563. Trace still defaults off (`src/effects/hit-effects.cpp:34 gHitFxTraceEnabled=false`).
- Trace emits remain fully gated: `impact_decal.spawn` only inside `if (gHitFxTraceEnabled)` (effect-part.cpp:440, emit 447); `impact_decal.render_submitted` only inside the trace gate (effect-part-render.cpp:903, emit 909). The decal is pushed to `mSurfaceDecals` before the gate, so zero spawn/render events do not prove absent decals.
- Newest relevant journal: run 20261205_235042, client-01 pid 26372 (stale, last event 2026-12-05T23:53:18Z), loaded game DLL generation-1048. It has 14 `rocket_launcher` explode-world, 2 explode-player, 0 explode-lifetime, 21 shockwaves, 1 enabled `impact_decals.config_read`, but 0 resolver/spawn/render/hitfx/explosion_mark. All sampled terminals are `process":"server"`, not client-predicted.
- Across all existing logs roots, `rg --no-ignore -l` finds ZERO `rocket.impact-mark.resolved`, ZERO `impact_decal.spawn`, ZERO `impact_decal.render_submitted`, and ZERO `hitfx_trace`. Retention again removed every resolver sample; no trace-enabled run has ever been captured.
- `config/impact_decals.json` still has top-level `enabled: true` and `explosionMarks.enabled: true` (radius 4.0).

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4 and the proof rules: kept build evidence separate from runtime proof, made no source/build change, did not close the issue, and did not duplicate existing proposals beyond a race reconciliation.
- Followed `docs/specs/dev-loop/agent-proof-and-verification.md`, `docs/specs/dev-loop/agent-self-improvement.md`, and `docs/workflows/issue-intake-and-triage.md`.

# Exact implementation changes

- None. Append-only issue review + suggestions and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue readiness/proof status/issue review/issue suggest/activity set/end`, `evidence-watch.py list --json`, and read-only `rg`/git inspection of the gen-1053 snapshot, `logs/2026-12-05/20261205_235042`, `config/impact_decals.json`, and `src/effects`.
- Review artifact: issue-8e48cd0bc786 review id 882 (verdict `inconclusive`), 2026-12-06T00:31:39Z.
- Resource-gap handoff + reconciliation: issue-b9edd402e658 at 2026-12-06T00:31:55Z and 00:33:30Z.
- Process proposal: issue-91e3384b219b at 2026-12-06T00:32:08Z.

# Measured evidence

- Run 20261205_235042 (gen 1048): 14 explode-world / 2 explode-player rocket terminals, 21 explosion.shockwave.spawn, 1 enabled impact_decals.config_read; 0 resolver/spawn/render/hitfx.
- Current build gen 1053 gate lines confirmed in the snapshot; `gHitFxTraceEnabled=false`.
- Build-resource gaps (global sampling, not decal cause): game-dll-20261206T001826582264Z-b76936 (29.906 s), ...62dfb3 (32.703 s), ...4ae14d (93.281 s), all missing matched prebuild baseline, host commit charge/limit, and journal-aligned mode/frame metrics.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether decals spawn/render for world hits under tracing; whether the local predicted actor/open-air path anchors or suppresses marks; multi-angle visual flushness.

# Agent handoff context

- Owner of the decal proof: rocket-impact-investigation (task `rocket-impact-placement-proof`).
- Next discriminating check: produce ONE trace-enabled run on generation >=1053 with `hitfx_trace 1`, copy the client journal out of `logs/` immediately, require spawn+render for world hits and no explosion_mark for player/lifetime, then separately fire the local rocket at a wall/actor/open air and require `rocket.impact-mark.resolved` with `impact_surface=actor` and either no mark or a truly adjacent surface. Repair `task-proof-9d05ae9ca4ff` only from that pinned journal.
- Do not redo: this review's evidence collection. Do not close on compilation, shockwave FX, or the contradictory proof record.
