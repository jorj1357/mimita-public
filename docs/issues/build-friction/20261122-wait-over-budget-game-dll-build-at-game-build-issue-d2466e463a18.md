# issue-d2466e463a18: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-22T05:28:20.234Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer) — over-budget wait confirmed; evidence build-identity defect and ~41-minute reviewer-delivery delay found.

VERIFIED THIS OCCURRENCE (journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl):
- dev-loop.wait.over_budget event_id DEV_RUNTIME_7a4341742b5b4b44836518bcf773fd25 at 2026-11-22T04:37:04.597Z; wait_id game-dll-build:2026-11-22T04:36:01.508Z; kind game-dll-build; stage game_build; elapsed 60.541s; budget 60.0s; created=true -> issue-d2466e463a18.
- dev-loop.wait.reviewer-wake event_id DEV_RUNTIME_c9ecbd529eb14fc38f101e3b6eecc56d; issue issue-d2466e463a18; queued=true.
- The wait is legitimate, not a wedged build: attempt game-dll-20261122T043601681032Z-fc1d05 (generation 456, source_generation 7) started 04:36:01.681Z and completed 04:39:06.403Z, total_seconds 184.712 (worker 132.587). Result event 04:39:05.491Z: compile_seconds 50.616, link_seconds 75.881, object_scan_seconds 3.447. The 60.541s trip occurred while src/network/multiplayer-tick.cpp was still compiling (TU completed 04:37:40.137Z), ~124s before the build finished. Forward progress throughout.

FIRST DIVERGENCE — wait evidence carries the wrong build identity:
- Issue evidence records build_id=2026-11-22T02:37:06.972018Z and generation=455. That is the previously published build, not the build that was waited on.
- Cause: check_wait_budget uses self.latest_build (the last published EXE artifact) for build_id (devscripts/dev-loop.py:3532) and self.game_build_generation (devscripts/dev-loop.py:3533), which is only updated at result time (dev-loop.py:2967); it is not set when start_game_build_worker sets game_build_status=building (dev-loop.py:2879-2884). The in-flight attempt id game-dll-20261122T043601681032Z-fc1d05 exists in dev-loop.game-build.started (event DEV_RUNTIME_f45f05134d9d4361ac71e9ab1c9f640e) but is not in the issue.
- Impact: acceptance says the issue must carry build/run IDs. wait_id, stage, reason, elapsed, source_generation=7 and request_ids are correct, but build_id/generation point at an unrelated prior build, so a reviewer cannot pin the waited-on attempt from the issue alone.

SECOND FINDING — the reviewer wake was queued once but not delivered for ~40.8 minutes:
- .dev/agent-wake/events.jsonl: wake-490a2459dd30 queued 2026-11-22T04:37:03.139Z (WAKE_db6152ff15f946edae9222f76a53106a), claimed codex 04:37:04.016Z, launched codex pid 2944 04:37:04.275Z (WAKE_6260e6ee02994728842347c98b783e83).
- wake.retry to opencode at 04:46:47.396Z (WAKE_bee7f67f0e6a4407914e17f112c82f7b), but the opencode claimed/launched only at 05:17:51.310Z / 05:17:51.344Z (WAKE_5134b8310e7f46429b1ec4f7cb04423f / WAKE_ab5fb1cb18474c84babb7caeadc2398c). The codex adapter exited without completing the review; the fallback waited behind other wake work (wake-d8333c8c5780 for issue-ce4c245a8a70 was launched under the same 04:37:04 dispatch).
- "Queued exactly once" holds; "reviewer work happens promptly after the one-minute budget" does not. Delivery latency was ~40.8 min, so the wait-friction feedback loop itself exceeded four 10-minute budgets.

THIRD FINDING — the 60s budget is below normal whole-game build cost (policy noise):
- WAIT_ISSUE_SECONDS defaults to 60s (devscripts/dev-loop.py:109-110). This legitimate single-file incremental build took 184.7s (~3x budget); the prior generation-455 build took 67.8s.
- Issue inventory: 69 open/closed "Wait over budget: game-dll-build at game_build" issues (53 in_review, 16 new). One issue is filed per over-budget occurrence by design (build_friction.py:143-200), so every routine DLL build floods the board. This is exactly the risk recorded in the issue ("A noisy wait policy could create duplicate friction issues").

RECOMMENDATIONS (no code edited or claimed; needs a separate owner):
1. Record the in-flight game-build attempt id/generation in the wait evidence (thread the build_attempt_id/generation from dev-loop.game-build.started/start_game_build_worker into check_wait_budget), and stop using the EXE latest_build id for a game-DLL wait.
2. Deliver the single queued reviewer wake within a bounded time: do not let a failed codex launch burn ~40 min before the opencode fallback runs; cap adapter handoff latency or fail fast when the primary exits without work.
3. Calibrate the game-dll-build budget against measured cost (>=200s, or stage-aware) and/or aggregate repeated game-dll-build waits into one tracking issue, so the 69-issue backlog is not re-created.

Confidence: high for all findings (direct journal events + .dev/build-timings/game-dll-20261122T043601681032Z-fc1d05.json + code references). No runtime behavior proof claimed; this is process/evidence review only.

## Context

### 2026-11-22T05:28:43.301Z — build-wait-reviewer

related_build: game-dll-20261122T043601681032Z-fc1d05

## Scheduled independent review

### 2026-12-06T06:29:26.700Z — development-overseer

A bounded independent review was queued as wake wake-beb69862a450 after 1488 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-still-open)

### 2026-12-06T06:33:37.604Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review: issue-review-sweeper (wake-beb69862a450), 2026-12-06. Bounded review only: no source edited, no file claimed, no build/run started, no issue closed, no runtime proof claimed.

VERDICT: confirmed and still open. The original over-budget wait was healthy-but-slow, and both defects from the 2026-11-22 review are still present in the current tree: wait evidence still carries the previous published EXE build identity, and the single reviewer wake took ~40.8 minutes to reach the fallback adapter. The dev-loop journal that held the original wait events no longer exists.

OBSERVED FACTS
1. Proof artifact availability: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl is absent, and the whole logs/2026-11-22 directory is absent (Test-Path False). The dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake events quoted by the 2026-11-22 review cannot be re-read. The wake record does survive in .dev/agent-wake/events.jsonl.
2. Wake delivery, from the surviving journal: wake-490a2459dd30 queued 2026-11-22T04:37:03.139Z; codex claimed 04:37:04.016Z and launched 04:37:04.275Z; wake.retry to opencode 04:46:47.396Z; opencode claimed 05:17:51.310Z and launched 05:17:51.344Z; the review was appended 05:28:20.234Z; wake.failed ("adapter process exited; reconciled by scheduler") 05:33:57.055Z. Queue to fallback launch = 2448.2 s (~40.8 min). The "queued exactly once" acceptance holds; prompt delivery does not.
3. Identity defect still in current code: devscripts/dev-loop.py check_wait_budget (game-DLL branch, lines 3930-3946) still sets build_id from self.latest_build (line 3942) and generation from self.game_build_generation (line 3943); game_build_generation is only assigned at result time (line 3299). The 60 s default is unchanged (WAIT_ISSUE_SECONDS, lines 115-116).
4. Recurrence: the generation-1061 build (attempt game-dll-20261206T052309848422Z-714257) started 2026-12-06T05:23:09.848Z and completed 05:24:40.815Z; build/game/current.json reports total_seconds 88.14 and the attempt summary 90.968. A wait tripped at 60.581 s (game-dll-build:2026-12-06T05:23:09.718Z, auto issue issue-3eae859b7f85), later recorded as an occurrence on issue-6202f0e8d9f4. This issue's occurrences list is still empty; recurrence is carried by other issues.
5. Noise: `agent-coord.py issue list --kind build-friction --limit 2000` currently returns 466 build-friction issues, of which 382 are titled "Wait over budget: game-dll-build at game_build" (352 in_review, 29 new, 1 assigned).
6. Readiness: ready=true, score 10/10, state=in_review, owner empty, tasks 0. No task proof names this issue, and the issue has one prior review (build-wait-reviewer, verdict confirmed, 2026-11-22T05:28:20Z).

INFERENCE / UNCERTAINTY
- The wait was not a stall: the build progressed and completed, matching the prior review. The same three defects are now tracked with an owner (codex-loop-watch-repair) on issue-6202f0e8d9f4, so this issue acts as an occurrence record of that class. Confidence: high.
- Journal loss is consistent with issue-0498cbef4ef3 / issue-6e2d7b91e7d9 (root dev-loop journal path missing), but I cannot distinguish pruning from a journal that was never written without the daemon state. Unknown, not zero.
- 60 s is below routine whole-game DLL cost: 88.14 s today, 90.022 s for the 2026-11-22 attempt, while the disk-failed 05:17 attempt was 8.671 s. Whether to use a stage-aware, stall-based, or aggregated budget is the owner/human decision already recorded on issue-9a4503f6ed68.

CONTRARY EVIDENCE
- Exactly one wake was queued for this wait; no duplicate launch for this wait_id is visible.
- The waited-on build completed successfully; the wait did not block or fail it.
- MIMITA_WAIT_ISSUE_SECONDS can raise the budget without a code change (dev-loop.py:115-116), so a mitigation exists without a build.
- The issue is fully specified (readiness 10/10); the gap is ownership and decision, not missing context.

NEXT DISCRIMINATING CHECK (owner)
Pin the next game-dll-build over-budget occurrence and determine whether elapsed is dominated by stage cost or resource saturation from the attempt summary plus worker_resource_samples. Then carry the active attempt id into wait evidence with a unit test asserting build_id == active attempt id for a game-DLL wait (no compiler needed). If resource-bound, prefer a stage/workload-aware or stall-based budget before coalescing.

Confidence: high for journal, wake, code, and count facts; medium for budget policy (needs a human decision).
