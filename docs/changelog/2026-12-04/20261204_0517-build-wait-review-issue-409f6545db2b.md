# issue-409f6545db2b Build Wait Review

# Task

- Task ID: bounded build-wait review issue-409f6545db2b (wake-f9976db319ab)
- Owner: build-wait-reviewer
- Focus: `Wait over budget: game-dll-build at game_build`, wait_id `game-dll-build:2026-12-04T04:42:06.381Z`, elapsed 60.424s.
- Summary: Verified the wait record and the single reviewer wake, identified the real in-flight build (attempt `game-dll-20261204T044206458536Z-4e6d4b`, generation 1023, success 295.537s), appended one review, and recorded the recurring stale-identity/truncated-reason defect on issue-6e08d89b55e3, the late-wake dispatch on issue-84c584957e65, and the duplicate-budget-class recurrence on issue-9a4503f6ed68. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T05:17Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits. This session edited no source and reverted nothing.
- Files written by this session: this changelog and append-only issue records via `issue review` / `issue_occurrence`. Temporary review/occurrence scripts were written under `C:\Users\guita\AppData\Local\Temp\opencode`, outside the repo.
- A separate concurrent `build-wait-reviewer` activation (wake-2a398894f3c3, issue-75fd4dd355fa) wrote its own review/occurrences/changelog at nearly the same time; this changelog covers only issue-409f6545db2b.

# Requested behavior

- Review the over-budget build wait issue, inspect the issue and dev-loop journal, complete missing fields, append the review and evidence, and avoid duplicate issues. Do not edit source, build, or claim another agent's files.

# Findings

- Wait proof present in `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`: line 267 `dev-loop.wait.reviewer-wake` at 2026-12-04T04:43:09.298Z (queued=true, adapter=codex, wake-f9976db319ab) and line 268 `dev-loop.wait.over_budget` at 04:43:09.300Z (created=true, issue-409f6545db2b). Both halves of the wait proof exist.
- The waited-on build was real work, not a stall: attempt `game-dll-20261204T044206458536Z-4e6d4b` (request build-request-2b8b5a657f60) started 04:42:06.458Z, completed 04:47:01.995Z, success=true, total 295.537s, generation 1023, source_generation 51, revision 122954f...; phases compile 264.742s, object_cache_scan 11.983s, link 4.001s, publish 0.800s; 24 TUs compiled / 642 skipped; `src/vehicles/vehicle-system.h` fanout 21 re-invalidated dependents. Slowest TUs: server-gamemode.cpp 157.885s, vehicle-system.cpp 137.280s, engine-tick-net 107.760s, engine-tick-camera 105.931s, engine-tick-render 102.806s.
- Budget context: the build note declared `expected_seconds=420`; the actual 295.537s was 124.463s under declared expectation. A flat 60s wait budget is below the declared/normal duration of this workload and fires on healthy builds; this wait crossed by only 0.424s.
- Resource context: mean host CPU 91.77%, peak 100%, minimum available memory 206.9 MB; max per-TU queue wait 248.567s (mean 125.627s). Direct observation. Inference only: host saturation likely inflated TU compile time; no claim that pressure is the sole cause.
- Identity/truncation defect recurred: issue evidence had `build_id=2026-12-03T23:03:43.407242Z` and `generation=1022` (last successful build at wait time), not the in-flight attempt id / generation 1023; and evidence.reason is again a mid-JSON tail. Root: `dev-loop._record_game_build_output` stores `line.rstrip()[-240:]` and `check_wait_budget` copies it while recording `self.latest_build`/`self.game_build_generation` (only assigned on completion). Occurrence appended to issue-6e08d89b55e3.
- Wake dispatch was late: one `wake.queued` 04:43:07.481Z; codex claimed/launched 04:43:09.163/.255Z (pid 12044) then exited with no review; `wake.retry` to opencode 04:53:02.725Z; opencode claimed/launched 05:04:04.197/.227Z (pid 29292). Queue-to-usable 1256.7s (~20m56.7s); retry-to-launch ~661.5s. Exactly-once queue held; bounded-time target did not. Occurrence appended to issue-84c584957e65.
- Duplicate class: hundreds of identical-title `Wait over budget: game-dll-build at game_build` files exist under `docs/issues/build-friction`; `record_wait_incident` dedupes only by per-attempt wait_id, so each over-budget build mints a new issue and wake. Occurrence/proposal appended to issue-9a4503f6ed68; no new issue created.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4, `docs/specs/dev-loop/agent-build-queue.md` (over-budget wait -> build-friction; repeated waits must propose a change and metric), and `docs/specs/dev-loop/build-time-observability.md`. Kept build evidence separate from runtime proof, made no source/build change, did not close the issue, and reused the existing generic wait-issue/wake owners.

# Exact implementation changes

- None. Append-only issue review/occurrence and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/activity set`, `issue_review`/`issue_occurrence` via the coordinator store, plus read-only inspection of `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`, `.dev/build-timings/game-dll-20261204T044206458536Z-4e6d4b.json`, `.dev/agent-wake/events.jsonl`, and `.dev/agent-wake/requests/wake-f9976db319ab.json`.
- Review artifact: issue-409f6545db2b review (verdict `pass` for record completeness only) at 2026-12-04T05:13:38.572Z.
- Occurrences: issue-6e08d89b55e3 seq 35385; issue-84c584957e65 seq 35386; issue-9a4503f6ed68 seq 35406.

# Measured evidence

- Wait elapsed 60.424s vs 60.0s budget; in-flight attempt total 295.537s, compile 264.742s, link 4.001s, object scan 11.983s, publish 0.800s, compiled 24 / skipped 642.
- Slowest TUs: `src/network/server-gamemode.cpp` 157.885s, `src/vehicles/vehicle-system.cpp` 137.280s, `src/engine/engine-tick-net.cpp` 107.760s; build note expected 420s (124.463s under).
- Resource: mean host CPU 91.77%, peak 100%, minimum available memory 206.9 MB; max per-TU queue wait 248.567s.
- Wake dispatch delta 1256.7s (one queued; codex primary failed, opencode fallback launched at 05:04Z).

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether the flat 60s game-dll-build wait budget should be calibrated by changed-TU/header-fanout or made progress-based; whether the identity/reason and wake-dispatch fixes are proven on a later wait.

# Agent handoff context

- Related recurring issues: issue-6e08d89b55e3 (stale/truncated wait evidence), issue-84c584957e65 (late reviewer wake dispatch), issue-9a4503f6ed68 (over-budget wait issue policy / duplicate-wait class), issue-136d4553ff92 (build observability/resource gaps).
- Next discriminating check: on the next game-dll-build wait, confirm the evidence carries the in-flight build_attempt_id/generation and a readable reason, and that one reviewer wake launches to a usable adapter within <=300s.
- Do not redo: this review's evidence collection. Do not close as fixed without owner/human review.
