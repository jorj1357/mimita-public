# issue-1b993fc06b5b Build Wait Review

# Task

- Task ID: bounded build-wait review issue-1b993fc06b5b (wake-a01f71716365)
- Owner: build-wait-reviewer
- Focus: `Wait over budget: game-dll-build at game_build`, wait_id `game-dll-build:2026-12-04T04:35:32.759Z`, elapsed 60.765s.
- Summary: Verified the wait record and the single reviewer wake, identified the real in-flight build (attempt `game-dll-20261204T043532848120Z-70f8a6`, generation 1022, success 114.5s), corrected the issue's related build/run identity, and appended one review. Recorded the recurring stale-identity defect on issue-6e08d89b55e3 and the late-wake dispatch on issue-84c584957e65. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T05:03Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits. This session edited no source and reverted nothing.
- Files written by this session: this changelog and append-only issue records via `agent-coord.py issue review/context` and the `issue_occurrence` API.

# Requested behavior

- Review the over-budget build wait issue, inspect the issue and dev-loop journal, complete missing fields, append the review and evidence, and avoid duplicate issues. Do not edit source, build, or claim another agent's files.

# Findings

- Wait proof present in `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`: line 231 `dev-loop.wait.reviewer-wake` at 2026-12-04T04:36:35.430Z (queued=true, adapter=codex, wake-a01f71716365) and line 232 `dev-loop.wait.over_budget` at 04:36:35.431Z (created=true, issue-1b993fc06b5b). Both halves of the wait proof exist.
- The waited-on build was real work, not a stall: attempt `game-dll-20261204T043532848120Z-70f8a6` started 04:35:32.848Z, `dev-loop.game-build.result` line 235 status=ok generation 1022 (total 113.735s, compiled 2, skipped 664, compile 89.171s, link 7.255s), `dev-loop.game-generation.ready` line 236 published at 04:37:28.324Z (duration 114.783s). The 60s threshold fired mid-compile of `src/npc/npc.cpp` (87.232s TU).
- Resource context: mean host CPU 93.32%, peak 99.93%, minimum available memory 2650.6MB; worker capacity repeatedly downscaled 6->3->2->1 for `host_saturated_aggressive_jobs`/`memory_aware_jobs`. The build was CPU/memory limited, not hung.
- Identity defect recurred: issue evidence had `build_id=2026-12-03T23:03:43.407242Z` and `generation=1021` (last successful build at wait time), not the in-flight attempt id / generation 1022. Root: `dev-loop.check_wait_budget` records `self.latest_build` and `self.game_build_generation`, which are only assigned on completion (dev-loop.py:3277, 3919-3921). Set `related_build`/`related_run` to the real attempt and run; occurrence appended to issue-6e08d89b55e3.
- Wake dispatch was late: one `wake.queued` 04:36:34.034Z; codex primary launched 04:36:35.387Z (pid 3648) then exited; `wake.retry` to opencode 04:43:09.135Z; opencode launched 04:53:02.694Z (pid 2376). Queue-to-usable 988.66s (~16m29s) vs the <=300s target. Exactly-once queue held; one-launch target did not. Occurrence appended to issue-84c584957e65.
- Systemic noise: the exact title `Wait over budget: game-dll-build at game_build` already appears in 379 `docs/issues` files. A flat 60s budget is below the whole-game DLL build floor (~114-295s observed today), so nearly every non-trivial build mints a new issue. This is already tracked on issue-9a4503f6ed68 (60s wait hook owner) with a 2026-12-04 proposal; not duplicated here.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4, `docs/specs/dev-loop/agent-build-queue.md` (Waiting policy: over-budget wait -> build-friction; repeated waits must propose a change and metric), and `docs/specs/dev-loop/build-time-observability.md` (build-friction triggers). Kept build evidence separate from runtime proof, made no source/build change, did not close the issue, and used existing generic wait-issue/wake owners.

# Exact implementation changes

- None. Append-only issue review/context/occurrence and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue review/issue context/activity set`, the `issue_occurrence` API, plus read-only inspection of `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`, `.dev/build-timings/game-dll-20261204T043532848120Z-70f8a6.jsonl`, `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-a01f71716365.json`, and `.dev/state.json`.
- Review artifact: issue-1b993fc06b5b review id 816 (verdict pass); related_build `game-dll-20261204T043532848120Z-70f8a6`, related_run `20261204_030120`.

# Measured evidence

- Wait elapsed 60.765s vs 60.0s budget; in-flight attempt total 113.735s, compile 89.171s, link 7.255s, worker_total 103.233s, compiled 2 / skipped 664.
- Slowest TU `src/npc/npc.cpp` 87.232s; next build `game-dll-20261204T044206458536Z-4e6d4b` published generation 1023 in 295.394s.
- Resource: mean host CPU 93.32%, peak 99.93%, minimum available memory 2650.6MB (attempt sidecar).
- Wake dispatch delta ~988.66s (one queued, codex launch then opencode fallback).
- Recurrence baseline: 379 `docs/issues` files with the identical wait title.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether the flat 60s game-dll-build wait budget should be recalibrated or made progress-based; whether the identity and wake-dispatch fixes are proven on a later wait.

# Agent handoff context

- Related recurring issues: issue-6e08d89b55e3 (stale wait identity), issue-84c584957e65 (late reviewer wake dispatch), issue-9a4503f6ed68 (60s wait hook / duplicate-wait policy), issue-916633ab3313 (snapshot-trash cleanup failures, separate), issue-136d4553ff92 (build observability/resource gaps).
- Next discriminating check: on the next game-dll-build wait, confirm evidence carries the in-flight build_attempt_id/generation, and that one reviewer wake launches within <=300s.
- Do not redo: this review's evidence collection. Do not close as fixed without owner/human review.
