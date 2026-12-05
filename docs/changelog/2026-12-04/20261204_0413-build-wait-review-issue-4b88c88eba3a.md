# issue-4b88c88eba3a Build Wait Review

# Task

- Task ID: bounded build-wait review issue-4b88c88eba3a (wake-eefbfe48c310)
- Owner: build-wait-reviewer
- Focus: `Wait over budget: game-dll-build at game_build`, wait_id `game-dll-build:2026-12-04T03:28:51.341Z`, elapsed 60.864s.
- Summary: Verified the wait, the issue fields, and the reviewer wake in the run journal. Confirmed the wait was a genuine over-budget build, set the issue's real build/run identity, and appended one review. Recorded the late-wake dispatch recurrence on issue-84c584957e65 and the stale-identity recurrence on issue-6e08d89b55e3. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T04:13Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits. This session edited no source and reverted nothing.
- Files written by this session: this changelog and append-only issue records via `agent-coord.py issue review/context` and the `issue_occurrence` API.

# Requested behavior

- Review the over-budget build wait issue, inspect the issue and dev-loop journal, complete missing fields, append the review and evidence, and avoid duplicate issues. Do not edit source, build, or claim another agent's files.

# Findings

- Journal `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`: line 105 `dev-loop.wait.over_budget` at 2026-12-04T03:29:54.670Z (created=true, issue-4b88c88eba3a) and line 104 `dev-loop.wait.reviewer-wake` at 03:29:54.669Z (queued=true, adapter=codex, wake-eefbfe48c310). Both halves of the wait proof are present.
- The waited-on build was real work: attempt `game-dll-20261204T032851426666Z-452936` started 03:28:51.426Z, succeeded 03:32:03.152Z (`dev-loop.game-build.result` line 108, status=ok, generation 1019), published at 03:32:06.215Z (`dev-loop.game-generation.ready` line 109, duration 193.922s). The 60s threshold fired while the build was genuinely compiling, so this is not a stalled or duplicate wait.
- Reason field is readable this time: `[GAME BUILD] revision=e17d3b5b... sources=665 jobs=1 ... cpu=98.59 ram_mb=1474.5`. The truncated-reason defect (issue-6e08d89b55e3) does not recur here.
- Identity defect recurred: issue evidence had `build_id=2026-12-03T23:03:43.407242Z` (stale `latest_successful_build_id`) and `generation=null`; the in-flight attempt id and generation 1019 were absent. Corrected `related_build`/`related_run` to the real attempt and run and recorded the telemetry occurrence on issue-6e08d89b55e3.
- Wake dispatch was late: one `wake.queued` at 03:29:53.284Z, codex primary launched pid 28176 at 03:29:54.628Z then exited, `wake.retry` at 03:46:07.967Z, opencode reviewer launched pid 27992 at 04:03:55.337Z. Two `wake.launched` events for one wait_id; queue-to-final-launch 2042.05s (~34m02s) vs the <=300s target. Exactly-once queue held; one-launch target did not. Occurrence appended to issue-84c584957e65.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4 and the build-friction/proof rules: kept build evidence separate from runtime proof, made no source/build change, did not close the issue, did not duplicate existing tracking issues, and used the existing generic wait-issue/wake owners.

# Exact implementation changes

- None. Append-only issue review/context/occurrence and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue review/issue context/activity set`, the `issue_occurrence` API, plus read-only inspection of the dev-loop journal, `.dev/build-timings/game-dll-20261204T032851426666Z-452936.json`, `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-eefbfe48c310.json`, and wait-budget source.
- Review artifact: issue-4b88c88eba3a review id 811 (verdict confirmed-expected-long-build); related_build/related_run set.

# Measured evidence

- Wait elapsed 60.864s vs 60.0s budget; attempt total 193.833s, compile 95.74s, link 27.85s, object_scan 44.546s, jobs=1.
- Slowest TU `src/npc/recast-navigation.cpp` 90.193s; postmortem note budget 180s, over by 13.833s.
- Resource sidecar: mean host CPU 91.07%, peak 99.87%, minimum available memory 514.9 MB.
- Wake dispatch delta ~2042.05s (one queued, two launched).

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether the flat 60s wait budget should be recalibrated; whether the identity and dispatch fixes are proven on the next wait.

# Agent handoff context

- Related recurring issues: issue-84c584957e65 (late reviewer wake dispatch), issue-6e08d89b55e3 (stale wait identity / reason field), issue-136d4553ff92 (build observability/resource gaps).
- Next discriminating check: on the next game-dll-build wait, confirm evidence.build_attempt_id matches the dev-loop.game-build.started attempt id and that one wake launches within <=300s.
- Do not redo: this review's evidence collection. Do not close as fixed without owner/human review.
