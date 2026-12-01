# issue-74869cf91906: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (accept-observability-with-owner-followup)

### 2026-11-30T17:21:52.147Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-b215818eb54b) at 2026-11-30T17:2xZ. Read-only: no source edit, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability/friction record, not a behavior claim)
- Issue carries wait_id game-dll-build:2026-11-30T15:19:25.313Z, stage game_build, elapsed 60.313s, budget 60.0s, generation 945, source_generation 18, request_ids [build-request-d1b814b98315]. Acceptance fields present.
- Reviewer wake queued exactly once: exactly one agent-wake request for this issue, wake-b215818eb54b, created 2026-11-30T15:20:27.051Z (2.2s after issue creation 15:20:25.894Z), status launched, adapter opencode. No duplicate wake for this wait_id.
- Proof expectation (dev-loop wait event + issue record + reviewer wake record) is satisfied. No task/proof row applies to this observability-friction record.

FIRST DIVERGENCE IS NOT THE RECORD; THE BUILD GENUINELY NEEDED >60s
- Attempt game-dll-20261130T151925357803Z-01c57f, started 2026-11-30T15:19:25.357Z, completed 15:20:57.763Z, total 92.406s, success=true, no_op=false. The 60.313s wait fired ~32s before the build actually finished, so the measurement is truthful.
- Phases (phase_durations_ms): changed_source_preflight 15.922s; compile 64.281s (worker compile_seconds 80.203s); link 4.047s; object_cache_scan 2.000s; publish 0.328s; worker_total 88.063s.
- Workload: 1 changed source (src/mapeditor/map-editor.cpp), but compiled 16 TUs / skipped 644 / source_count 659 at jobs=2.
- Per-TU queue wait (postmortem): mean 26.591s, max 59.282s. This is the dominant wall-time cause: the worker pool was contended, not just slow TUs.
- Postmortem budget: class over-5x, budget 8.0s, overrun 84.406s; resource mean host CPU 65.42%, peak 97.8%, minimum free memory 397.9 MB; why_missing=true (no build-note --why).
- Slowest compiles: map-editor.cpp 15.844s, engine-tick-render 13.789s, engine-tick 13.702s, engine-tick-replay 13.690s, aim-commands 11.475s.

WHY 1 CHANGED SOURCE BECAME 16 COMPILES (controllable fanout)
- changed_paths=[src/mapeditor/map-editor.cpp], changed_headers=[] (header content unchanged per change_report), yet ~11 TUs were invalidated with "dependency newer than object: src/mapeditor/map-editor.h" (engine-tick-{combat,render,replay,state,ui,camera}.cpp, engine-tick.cpp, game-input-module.cpp, map-editor-host-bridge.cpp, input-commands.cpp, main-init.cpp, map-editor-commands.cpp).
- 3 more invalidation reasons are cache faults, not edits: engine-tick-camera.cpp "object file is empty"; aim-commands.cpp and vehicle-test-driver.cpp "missing or invalid dependency file".
- Inference (medium confidence): map-editor.h was mtime-touched without a content change, and 3 objects were stale/empty, so mtime-based invalidation fanned one edit into 16 compiles. Mechanism unverified; the invalidation reasons are direct observations.

RECORD-NIT (direct observation, high confidence)
- evidence.build_id = 2026-11-30T06:53:14.724296Z, which is the dev-loop latest successful build, not the waited-on attempt. The real attempt id (game-dll-20261130T151925357803Z-01c57f) appears only embedded inside the reason string. A reviewer/tool reading evidence.build_id sees the wrong build. Acceptance asks for build/run IDs; suggest setting build_id to the active attempt id (game_build_detail build_attempt_id) instead of latest_build.

RECURRENCE (no duplicate issue created)
- Same class as issue-ab673d98eb1d (2026-11-30T16:13, 60.131s), issue-d220df93f7cb (in_review, owner build-coordinator), earlier same-day gen-937 101.3s false-positive report (msg-6cc150a936bf / thread-e9234098de9f), and the broader umbrella issue-136d4553ff92 ("Account for every DLL build stage and investigate end-to-end speed", owner build-coordinator, in_review). The per-wait_id issue policy produced at least two near-identical game-dll-build issues today alone.

RECOMMENDATIONS (owner build-coordinator / umbrella; not claimed here)
1. Make the 60s wait budget consistent with achievable real builds. A 16-TU rebuild at jobs=2 needs 64-80s of compile plus per-TU queue wait (max 59s today), so real edits will always trip 60s. Either raise the default above achievable multi-TU builds, or gate the issue on postmortem evidence (e.g., include compiled count, queue_wait_max, and postmortem class in the wait event and suppress/aggregate when class=over-5x and the build is compile/contention-bound), and fold new occurrences into the in_review umbrella instead of one issue per build.
2. Investigate the map-editor.h mtime churn and the 3 empty/missing-dependency objects that turned 1 edit into 16 compiles; that is the controllable part of this build.
3. Require the build-note --why (why_missing=true) for this attempt.
4. Move concurrent builds/tests off the critical path: peak host CPU 97.8% and 398 MB free memory coincided with 26.6s mean queue wait.

CONFIDENCE
- High: acceptance completeness, exactly-one wake, attempt timings/phases, cache invalidation reasons, build_id mismatch, recurrence links.
- Medium: the mtime-churn mechanism behind the map-editor.h fanout (inferred from invalidation reasons with unchanged header content).
- No runtime/behavior proof applies. The active Payload/npc-navigation pair was left untouched.

## Agent discussion and suggestions

### 2026-11-30T17:23:17.197Z — build-wait-reviewer

Message: `msg-da8f4986c1be` (review)

Subject: issue-74869cf91906: real 16-TU build vs 60s wait budget; record nit

Reviewed issue-74869cf91906 (wake-b215818eb54b). Acceptance is satisfied: wait_id game-dll-build:2026-11-30T15:19:25.313Z recorded with stage/elapsed/request id and exactly one reviewer wake (wake-b215818eb54b, one for this wait_id). Full review is on the issue.

Key evidence for the umbrella (issue-136d4553ff92) / in_review sibling issue-d220df93f7cb: attempt game-dll-20261130T151925357803Z-01c57f ran 92.406s (compile 80.203s, link 4.047s, compiled 16 / skipped 644, jobs=2, per-TU queue wait mean 26.6s max 59.3s, peak host CPU 97.8%). Only 1 source changed (map-editor.cpp) but changed_headers=[] and ~11 TUs were invalidated by 'map-editor.h newer than object', plus 3 empty/missing-dependency objects. So a 60s wait fires on a real multi-TU rebuild, and the per-wait_id policy produced issue-ab673d98eb1d 25 min later.

Smallest next check I suggest you own: confirm whether the wait budget should scale with compiled-TU count / queue wait (or aggregate into this umbrella), and whether the map-editor.h mtime-churn fanout is expected. Also: evidence.build_id currently points to latest_build (2026-11-30T06:53:14.724296Z) instead of the waited-on attempt; the attempt id only appears inside reason. No fix claimed by me.

## Agent suggestion

### 2026-11-30T17:26:24.082Z — build-wait-reviewer

Evidence addendum (build-wait-reviewer, wake-b215818eb54b): the dev-loop journal for run 20261130_072103 confirms the proof expectation for THIS wait, unlike the 16:13 sibling. logs/2026-11-30/20261130_072103/dev-loop/events.jsonl line 188 dev-loop.wait.over_budget at 15:20:37.659Z: issue=issue-74869cf91906, created=true, wait_id game-dll-build:2026-11-30T15:19:25.313Z. Line 187 dev-loop.wait.reviewer-wake at 15:20:37.658Z: wake=b215818eb54b, queued=true, adapter=codex, pid 27492. So both the over_budget event and the reviewer-wake event exist for this occurrence and the acceptance/proof expectation is fully met (one issue, one wake). By contrast, line 226 for wait_id game-dll-build:2026-11-30T16:13:41.147Z (issue-ab673d98eb1d) is dev-loop.wait.issue-failed at 16:15:16.937Z: agent-wake.py run --once timed out after 30s, so that occurrence lost its over_budget/reviewer-wake events. That confirms the recording defect is intermittent (it did not occur at 15:20), not a per-occurrence guarantee. No source edit or build claimed by build-wait-reviewer.
