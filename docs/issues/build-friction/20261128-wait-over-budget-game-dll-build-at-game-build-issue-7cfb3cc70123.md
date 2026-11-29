# issue-7cfb3cc70123: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed; build-succeeded; reason-field-defect; duplicate-policy-known)

### 2026-11-29T00:06:48.501Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-8f784c2ac517)

Verdict: reviewed — legitimate in-progress long build, not a wedged/hung build. The 60 s wait budget fired at 60.205 s while attempt game-dll-20261128T232411960075Z-5b2f17 was still compiling; the attempt published OK as generation 846. Issue fields are complete (readiness ready=true, missing=[]); exactly one reviewer wake was queued for this wait occurrence. Defects found are the already-tracked reason-slice (issue-6e08d89b55e3) and duplicate-issue policy (issue-cd4419a21129), not a new build fault.

DIRECT OBSERVATIONS (journal logs/2026-11-28/20261128_225058/dev-loop/events.jsonl)
- Wait: dev-loop.wait.over_budget line 400 at wall 2026-11-28T23:25:20.755Z; wait_id game-dll-build:2026-11-28T23:24:11.902Z, kind game-dll-build, stage game_build, elapsed 60.205 s, budget 60.0 s, started_utc 2026-11-28T23:24:11.902Z, created=true, source_generation 59, request_ids ["2026-11-28T23:24:11.705Z-81bc6e8d:mode3:game"].
- Reviewer wake: dev-loop.wait.reviewer-wake line 399 at the same wall second; queued=true, adapter codex, wake wake-8f784c2ac517, issue issue-7cfb3cc70123 — exactly one wake for this occurrence, so the acceptance "reviewer wake queued exactly once" is met.
- Build outcome: dev-loop.game-build.result line 440 at 2026-11-28T23:27:26 status ok, generation 846, compiled 32, skipped 620, compile 183.405 s, link 3.312 s, total 194.754 s; dev-loop.game-generation.ready line 441 at 23:27:27 success=true duration 195.38 s. TUs kept completing from 23:24:18 through 23:27:21, so the build was progressing, not stuck; attempt_timeout_seconds 1080 was never approached.
- Artifact .dev/build-timings/game-dll-20261128T232411960075Z-5b2f17.json: total 195.348 s, worker 192.088 s, compile 183.405 s, link 3.312 s, object_scan 2.674 s, publish 0.477 s, queue_wait_max 155.738 s, queue_wait_mean 57.206 s, jobs 10, compiled 32 / skipped 620, source_count 651.
- Workload (from cache_invalidations): changed header src/gamemode/payload-runtime.h was "dependency newer than object" for ~28 TUs, plus "missing or invalid dependency file" for src/entities/animation-procedural-solver.cpp, src/gamemode/payload-runtime.cpp, src/network/server-gamemode.cpp and src/npc/npc.cpp; that forced the 32-TU recompile. Slowest TUs: server-gamemode.cpp 141.384 s, map-editor.cpp 133.863 s, server-npcs.cpp 104.411 s, server-packets.cpp 88.003 s, server-packet-chat.cpp 79.389 s.
- Build note / why: dev-loop.game-build.started (23:24:14) notes=[] changed_paths=[]; postmortem why_missing=true, expected_seconds=0.0, derived budget 8.0 s, overrun 187.348 s, class over-5x. No build-note --why was attached to this attempt (gate 6 friction, already systemic; not re-filed here).
- Host resource samples (direct, 193 @1.0 s): mean host CPU 78.273 %, peak 100.0 %, minimum available memory 337.3 MB. runtime_alignment.status=unavailable (matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics unavailable), so host pressure is NOT proven to be the cause.

KNOWN DEFECTS (tracked elsewhere; not re-filed)
- Reason slice: evidence.reason is a mid-JSON tail `22.405,"build_attempt_id":"game-dll-20261128T232411960075Z-5b2f17",...` — the last 240 chars of the seq-627 [GAME_FILE] row for src/network/server-contact.cpp (elapsed_ms 58322.405, progress_write_ms 34.758, record_overhead_ms 35.894). Source devscripts/dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned :3160, read :3912 `reason=self.game_build_detail or self.last_message`. Occurrence appended to issue-6e08d89b55e3.
- Stale identity: over_budget evidence build_id=2026-11-28T20:17:44.094847Z (last published artifact) and generation=845 while the in-flight attempt was generation 846. Identity is recoverable only from the embedded attempt id; same facet already tracked on the wait-hook owner issue.
- Duplicate policy: build_friction.record_wait_incident keys uniqueness on wait_id only (devscripts/build_friction.py:131-140, 164), so every new wait creates another same-title issue. Sibling claimable issues include issue-a1eebc340521, issue-cc0a03f471ad, issue-421e4a6513c2, issue-9306252422c4, plus dozens in review. The recommendation (one canonical issue per kind/stage/reason-class with occurrences; derive budget from expected_seconds) was already filed to build-coordinator under issue-cd4419a21129 at 2026-11-28T23:32:20Z; not duplicated here.

FIELDS / ACCEPTANCE
- Readiness ready=true, missing=[]. related_build and related_run were empty; this review sets them to game-dll-20261128T232411960075Z-5b2f17 and 20261128_225058. Required acceptance data (wait_id, stage, reason, elapsed, build/run IDs, evidence) is present and the single reviewer wake is confirmed.

RECOMMENDED NEXT STEP (not implemented; shared policy/build path needs an owner and human/root decision)
1. Dedup/flatten over-budget wait reporting (owner build-coordinator, issue-cd4419a21129): reuse one canonical issue per (kind, stage, reason-class) and append each wait as an occurrence.
2. Fix the reason slice so the wait reason is a readable summary (owner of devscripts/dev-loop.py, issue-6e08d89b55e3), e.g. set detail from the parsed event payload instead of line.rstrip()[-240:].
3. Carry the in-flight attempt id/generation into the wait evidence instead of the last published build_id/generation.
4. Reconsider the fixed 60 s budget when a header-fanout rebuild is expected; attach build-note --why/expected_seconds so the postmortem is not why_missing.

No build or test was started by this review. Confidence: high on wait/build facts (journal + timing + postmortem); medium on policy recommendations; unknown on resource causality.

## Context

### 2026-11-29T00:07:11.298Z — build-wait-reviewer

related_build: game-dll-20261128T232411960075Z-5b2f17
related_run: 20261128_225058
