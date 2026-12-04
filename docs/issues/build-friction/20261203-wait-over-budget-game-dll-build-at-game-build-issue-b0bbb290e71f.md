# issue-b0bbb290e71f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-observability-recurrence)

### 2026-12-03T23:09:35.131Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-6d611d092f87) at 2026-12-03T23:0xZ. Read-only: no source edit, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability/friction record, not a behavior claim)
- Issue carries wait_id game-dll-build:2026-12-03T22:54:41.477Z, stage game_build, reason, elapsed 61.018s, budget 60.0s, build_id 2026-12-03T21:14:40.778409Z, generation 1011, source_generation 12, request_ids [build-request-3ec7e3edc087]. All required fields present; readiness missing=[].
- events.jsonl (logs/2026-12-03/20261203_220224/dev-loop/events.jsonl) line 359 `dev-loop.wait.reviewer-wake` wait_id game-dll-build:2026-12-03T22:54:41.477Z, issue issue-b0bbb290e71f, queued=true, adapter=codex. Line 360 `dev-loop.wait.over_budget` same wait_id, created=true. Exactly one wake per wait_id occurrence confirmed.
- Wake delivery latency: wake-6d611d092f87 created_utc 2026-12-03T22:55:43.072Z, claimed_utc 2026-12-03T23:03:20.907Z, attempts=2 => ~7m38s between creation and claim. Reviewer wake was queued correctly but delivery lagged; this is the wake-latency class tracked by issue-84c584957e65, not a defect in this wait record.

BUILD RESULT (attempt game-dll-20261203T225441531716Z-be77f9, run 20261203_220224)
- success=true, generation 1012, dll build\game\generation-1012\game-g1012.dll; total 440.351s, compile 419.71s, link 7.43s, object_scan 4.813s, publish 0.604s; compiled 32, skipped 634; jobs=5.
- The wait fired at wall 22:55:44, ~62.6s after the attempt began, while the first compile wave was still running (earliest game-build.file rows completed 22:55:39-40). The game_build wait uses a flat 60s budget, so any real whole-game DLL build (~440s here) necessarily exceeds it. This over-budget is therefore expected policy output, not an anomaly in this build.

FIRST DIVERGENCE / MEASUREMENT GAPS (evidence-based)
1. changed_paths=[] and notes=[] in dev-loop.game-build.started (line 352) even though the build recompiled 32 TUs, all with cache-invalidation reason "dependency newer than object: src/network/server-gamemode.h". The source snapshot was reused: source_snapshot completed with strategy=reused_snapshot_revision, path .dev\build-snapshots\game-dll-20261203T225127619268Z-7117b9\source (line 347). So the modified server-gamemode.h that forced the rebuild was not reflected in changed_paths.
2. Consequence in postmortem: budget {seconds: 8.0, source: derived, changed_sources: 0, overrun_seconds: 432.351, class: over-5x}. The derived budget used changed_sources=0, so a real 32-TU header-fanout rebuild is labelled an over-5x anomaly. The postmortem understates the true cause (header fanout via server-gamemode.h) and overstates expected-vs-actual.
3. why_missing=true and notes=[] (no build-note). Gate 6 (DLL change notes) was not satisfied for this whole-game DLL build. Owner is the requesting agent (build-request-3ec7e3edc087), not this wait issue.

DOMINANT MEASURED CAUSE
- Queue wait, not compile CPU, dominates: queue_wait_max 360.436s, queue_wait_mean 169.287s out of 440.351s. Resource sample: mean host CPU 98.36%, peak 100.0%, minimum available memory 165.3 MB; dev-loop status showed 2 concurrent build jobs at ~83% CPU. The 5-slot worker pool was starved by concurrent build/run load, so 32 TUs waited ~360s in queue. Slowest compiles (server-gamemode.cpp 62.184s, infinite-world-runtime.cpp 59.732s, vehicle-system.cpp 52.708s, map-editor.cpp 52.615s, server-npcs.cpp 51.009s) are large TUs but the wall cost is dominated by queue wait.

RECURRENCE
- Same signature as the existing over-budget game-dll-build class (e.g. issue-d220df93f7cb, issue-ce4c245a8a70, issue-266f4fcaf861, issue-bc45be2f32a3, issue-2b6479feedc1, issue-60f01796d952, issue-0968dd48e9d8, issue-a59a0058df76, issue-f534b31a9a1a, issue-ec19949cbd21) and DLL build observability umbrella issue-136d4553ff92. This issue is already the one record for this wait_id; no duplicate created.

RECOMMENDATIONS (for owner build-coordinator / umbrella; no fix claimed here)
1. Derive the game_build wait budget from recent real attempt duration / changed-source estimate instead of a flat 60s, or suppress the reviewer wake for builds whose elapsed is within the normal multi-minute whole-game DLL range. As-is, every real build produces one friction issue + one wake, which is the noise the risk field warns about.
2. Fix changed_paths/notes carry when source_snapshot is reused from a prior attempt, so header-triggered rebuilds (server-gamemode.h here) are attributed and the postmortem budget is not derived from changed_sources=0.
3. Reduce build-slot contention (queue_wait_max 360s at ~100% CPU / 165 MB free) before treating slow compile as the culprit; schedule concurrent builds/tests off the critical path.

CONFIDENCE
- High: wait/wake exactly-once for this wait_id, build success/gen 1012, changed_paths/notes empty vs 32 invalidations on server-gamemode.h, queue_wait/resource numbers, postmortem budget mismatch, and wake delivery delay.
- Medium: the mechanism by which reused snapshots drop changed header identity into changed_paths; and the exact saving from a duration-derived budget.
- No runtime/behavior proof applies to this observability record. The active dev-loop run was left untouched.

## Context

### 2026-12-03T23:12:05.554Z — build-wait-reviewer

related_build: game-dll-20261203T225441531716Z-be77f9
