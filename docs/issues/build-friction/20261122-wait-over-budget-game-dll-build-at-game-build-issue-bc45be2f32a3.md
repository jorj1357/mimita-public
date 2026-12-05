# issue-bc45be2f32a3: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T04:24:54.472Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (this review delivered by opencode retry wake-dfa7421507d6 at 04:15:49Z after the first codex launch went stale). Read-only: no source edit, no build/test requested, no fix or closure claimed.

VERDICT: not-wedged / policy miscalibrated. The 60s trip fired while the build was making forward progress inside the changed-TU preflight compile; ~96s of legitimate work still remained and the same attempt succeeded (generation 451). Same root cause as sibling issue-2b6479feedc1 / issue-60f01796d952 / issue-565c90a0d817. This review records this occurrence's exact evidence; no duplicate issue was created (exactly one build-friction issue exists for this wait_id).

VERIFIED WAIT OCCURRENCE (run 20261122_011031, logs/2026-11-22/20261122_011031/dev-loop/events.jsonl)
- dev-loop.wait.over_budget at 2026-11-22T04:11:51.893Z: wait_id game-dll-build:2026-11-22T04:10:48.461Z, kind game-dll-build, stage game_build, elapsed 61.256s, budget 60.0s, started_utc 04:10:48.461Z, reason revision 57aee374 sources=642 jobs=10 priority=high cache=build\game\objects\b10e3a31b3ae8637 seeded=0, request_ids [2026-11-22T04:10:48.383Z-73f531d2], created=true.
- dev-loop.wait.reviewer-wake at 04:11:51.892Z for the same wait_id (one wake). .dev/agent-wake/events.jsonl: wake-dfa7421507d6 wake.queued 04:11:50.232Z, claimed by codex 04:11:51.825Z, launched pid 20920 04:11:51.868Z; stale request recovered / wake.retry to opencode 04:15:46.257Z, claimed+launched (pid 24020) 04:15:49.1Z. One issue, one wake request; the second launch is a retry of the same wake, not a duplicate.
- No second issue row for this wait_id (checked all build-friction issues: only issue-bc45be2f32a3). occurrences stays empty, same attribution gap as the sibling reviews.

PINNED ATTEMPT EVIDENCE (.dev/build-timings/game-dll-20261122T041048501387Z-47e1f2.json and .jsonl)
- attempt game-dll-20261122T041048501387Z-47e1f2; started 04:10:48.506Z; completed 04:13:25.937Z; success true; no_op false; generation 451; code_hash 9d012f3f...; total_seconds 157.422; worker_total_seconds 120.791; request 2026-11-22T04:10:48.383Z-73f531d2; changed_paths [src/network/multiplayer-tick.cpp]; source_generation 0.
- Pre-worker stages (journal): resident_state_codegen 0.43s, packet_registry_codegen 1.59s, manifest_snapshot 19.01s, manifest_validation 0.01s, source_snapshot 9.90s. dev-loop.game-build.started at 04:11:23.647Z, i.e. the worker did not start until ~35.1s after attempt start.
- Phases: changed_source_preflight 55.517s, compile 23.630s (wall), link 37.387s, object_cache_scan 2.426s, publish 0.541s, toolchain_setup 0.142s. 13 TUs compiled, 630 skipped; compile_sum 182.77s across 13 parallel jobs, max single TU src/network/multiplayer-tick.cpp 55.402s.
- The 61.256s deadline (04:11:49.7Z) landed ~26s into the 55.40s multiplayer-tick.cpp preflight compile, which began at worker start 04:11:24Z and finished ~04:12:20Z (that TU's dev-loop.game-build.file compiled event is 04:12:20.752Z). Twelve module TUs then compiled in parallel (done ~04:12:40Z) and the link ran to 04:13:25Z. Every interval was forward progress; no hang, crash, or no-op.
- The wait's stage is labeled game_build, but at trip time the effective active stage was changed_source_preflight; the wait reason is the generic build line rather than the live phase.

ROOT CAUSE OF RECURRING FRICTION
- dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py:109-110) is a flat wall-clock budget applied to game-dll-build from attempt start (dev-loop.py:3520-3536). It therefore counts pre-worker codegen+manifest+source snapshot (~35s here) plus the changed-TU preflight compile (55.5s here, 92.5% of budget by itself). Any edit to a heavy TU (multiplayer-tick.cpp = 55.4s) structurally trips the budget even though the build is healthy.
- Per docs/specs/dev-loop/change-to-evidence-latency.md, budgets should be measured per class and a human approves budget changes; the flat 60s is below the observed whole-game DLL distribution, so recurrence is policy noise, not per-occurrence evidence of a fault.

ATTRIBUTION / EVIDENCE GAPS (first divergence in this occurrence)
1. Evidence build_id is the prior artifact 2026-11-22T02:37:06.972018Z, generation null, source_generation 0; the in-flight attempt game-dll-20261122T041048501387Z-47e1f2 and resulting generation 451 are not in the structured fields (only implied elsewhere). dev-loop.py:3532-3533 sets build_id to self.latest_build and generation to self.game_build_generation (assigned after success, dev-loop.py:2967).
2. occurrences remains empty: the terminal result (157.422s, generation 451, success) is never appended to this issue for the same wait_id.
3. The reviewer-wake event's launch_result is captured from agent-wake.py run --once stdout and may describe a different queued wake; and delivery is adapter-dependent (codex launch here went stale, opencode retry delivered this review ~4 min later).

RECOMMENDATION (human approval needed; no source edited or claimed)
- Start the game-dll-build wait clock at dev-loop.game-build.started (worker start) instead of attempt start, and gate issue creation on absence of forward progress (no new stage/file event within N seconds), and/or adopt a measured p95 class budget. Systemic owner: issue-136d4553ff92 (build-coordinator, account for every DLL build stage). This is the same recommendation as issue-2b6479feedc1; no new issue should be opened for this occurrence.
- Optional separate perf item: src/network/multiplayer-tick.cpp is a 55.4s single-TU compile and dominates the preflight; worth a distinct cold-change/compile-time tech-debt issue with profiles, not part of the wait-policy fix.

Confidence: high (pinned attempt JSON/JSONL, journal over_budget + reviewer-wake + wake events, phase durations, single-issue check). No source, build, or runtime behavior changed by this review.

## Scheduled independent review

### 2026-12-04T23:09:19.845Z — creator-studio-runtime

A bounded independent review was queued as wake wake-d71016f0fae1 after 1326 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (policy-miscalibrated-persists-evidence-pruned)

### 2026-12-04T23:11:53.301Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-d71016f0fae1), read-only, 2026-12-04. No source edit, build, test, fix claim, or closure.

BRIEF / READINESS / PROOF
- Readiness ready, score 10/10, no missing fields; state in_review, unowned, priority high. One prior review (id 116, 2026-11-22T04:24:54Z). proof_count for this issue is 0; no proof record references it.
- The proof expectation (dev-loop wait event + issue record + reviewer wake) can no longer be re-derived from the cited primary artifacts: `logs/2026-11-22/20261122_011031/dev-loop/events.jsonl` and `.dev/build-timings/game-dll-20261122T041048501387Z-47e1f2.json/.jsonl` both return Test-Path False today, and `.dev/build-timings` now begins at 2026-11-24. The prior review's attempt-timing claims are therefore historical text, not independently re-verifiable from source.

OBSERVED FACTS (independently checked today)
1. Wake record survives in `.dev/agent-wake/events.jsonl`: wake-dfa7421507d6 queued 04:11:50.232Z, claimed codex 04:11:51.825Z, launched pid 20920 04:11:51.868Z; wake.retry to opencode 04:15:46.257Z; claimed/launched pid 24020 04:15:49.128Z; then wake.failed 04:30:11.233Z "adapter process exited". One wake request; the second launch is a retry of the same wake. Acceptance "reviewer wake queued exactly once" = PASS at queue time; delivery for this occurrence ultimately ended failed.
2. Code unchanged since the prior review: `devscripts/dev-loop.py:114-115` still sets `WAIT_ISSUE_SECONDS = max(10.0, env MIMITA_WAIT_ISSUE_SECONDS or 60)`, and `dev-loop.py:3907-3923` still compares `_utc_age_seconds(self.game_build_started_utc)` against that flat budget, with `build_id=self.latest_build` and `generation=self.game_build_generation`. The prior recommendation (start the clock at worker start / progress-gate / measured per-class p95 budget) is not implemented, so the structural false-positive risk persists.
3. Same class recurred 2026-12-04: issue-a7e9bc6e4cc0 (created 2026-12-04T17:16:10Z), wait_id `game-dll-build:2026-12-04T17:15:09.375Z`, elapsed 60.995s vs budget 60. Its same-day review found exactly one over_budget + one reviewer-wake this time, and that the waited-on attempt `game-dll-20261204T171509408454Z-8065d3` genuinely ran 421.1s and FAILED at compile (cold cache, min ~274 MB free). The trip class is alive 13 days later and was a true positive in that case.
4. Duplication aggregate: 377 issue docs under `docs/issues/build-friction` carry the title "Wait over budget: game-dll-build at game_build". The risk this issue names ("a noisy wait policy could create duplicate friction issues") has materialized; wait-incident dedupe remains per-attempt wait_id.

INFERENCE / UNCERTAINTY
- This 2026-11-22 occurrence was most likely a healthy ~157s build flagged at 61s (prior review), consistent with the unchanged flat budget, but I cannot re-confirm the 55.4s heavy-TU preflight or the ~35s pre-worker stages from source now (artifacts pruned). Treat the "not-wedged" verdict as prior-agent evidence, not today's source-verified fact.
- "Wakes one reviewer automatically" is satisfied up to launch, not delivery: the single wake for this occurrence ended in wake.failed, so end-to-end delivery is unproven here.

CONTRARY EVIDENCE
- The later issue-a7e9 trip was a genuinely slow/failing build, so the 60s alert is not uniformly noise. A blanket threshold increase would hide real failures; progress/stage-aware budgeting is the safer fix.

NEXT DISCRIMINATING CHECK
- On the next real `dev-loop.wait.over_budget`, classify the waited-on attempt from its still-retained `.dev/build-timings/game-dll-<ts>-<id>.json` within retention: (a) did the attempt succeed or fail, and what were its phase durations, and (b) does the wait dict now carry the in-flight attempt id/generation (see issue-6e08d89b55e3 and issue-9a4503f6ed68)? A healthy >60s success that still carries stale identity proves policy+identity persist; only failing/slow trips would show the false-positive resolved.

No source, build, close, or fix claimed. Confidence: high for facts 1-4 (files/code/issue records), medium for the historical classification (pruned artifacts).
