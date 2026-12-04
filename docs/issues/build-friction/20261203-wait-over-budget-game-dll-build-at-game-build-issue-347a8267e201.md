# issue-347a8267e201: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-flat-budget-journal-loss)

### 2026-12-03T21:39:13.991Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-9a6c7b02ec55) at 2026-12-03T21:33Z. Read-only: no source edit, no compiler/build/worker/dev-loop/test/runtime started by this agent, no fix or closure claimed.

## Acceptance / readiness
- readiness ready=true, missing=[] before this review.
- Wait identity: wait_id game-dll-build:2026-12-03T20:58:07.653Z; kind game-dll-build; stage game_build; elapsed 60.723s; budget 60.0s; started_utc 2026-12-03T20:58:07.653Z; source_generation 28; request_ids [build-request-5a1524aef72a].
- PASS: wait_id, stage, elapsed and evidence are present; exactly one issue was created (coord.issue.opened 20:59:08.445Z) and exactly one reviewer wake was queued (wake-9a6c7b02ec55, wake.queued 20:59:08.892Z).
- PARTIAL: no run_id; recorded build_id is 2026-12-02T11:50:21.385428Z (the last published artifact) not the in-flight attempt; recorded generation=null while the in-flight generation was 999; reason is an unreadable mid-JSON tail. Known identity/reason defects (issue-9a4503f6ed68, issue-6e08d89b55e3).
- FAIL (journal half of proof_expectation): no dev-loop.wait.over_budget and no dev-loop.wait.reviewer-wake row exists for this wait_id in retained logs/2026-12-03/*/dev-loop/events.jsonl or the .dev ledgers; only coord.issue.opened and wake.queued exist. Known journal-loss class (issue-6e2d7b91e7d9).

## The wait was real work, not a stall
- Waited-on attempt: game-dll-20261203T205807665310Z-796b11, started 20:58:07.665Z, completed 21:02:12.599Z, success=true, generation 999, revision 356eacc526223869b97cf56e89f4476778e9236c3b5c5797e06a0dd46052a77f, source_generation 28 (.dev/build-timings/game-dll-20261203T205807665310Z-796b11.json).
- Cost: total 244.934s; compile 216.147s; link 13.744s; object scan 4.682s; queue_wait_max 175.847s; queue_wait_mean 65.935s; compiled 35 / skipped 631. Changed paths include src/gamemode/disaster-primitives.h and src/network/vehicle-seat-policy.h (header fanout 26, note 47f10b494a63, agent rl-controls, declared expected_seconds 600 => postmortem class "under", overrun -355.066s).
- The 60s crossing happened mid-compile: slowest TUs map-editor 78.028s, server-gamemode 72.85s, server-npcs 57.36s, server-world-destruction 56.164s, infinite-world-runtime 55.195s. The build continued to success ~184s after the alarm, so this is not a hang.
- Resource: mean host CPU 98.016%, peak 100.0%, minimum available memory 7,839,744 B (~7.5 MiB), 240 samples @1s; runtime_alignment unavailable (no matched fresh server/client pair). A resource-saturated but productive build.

## Dispatch
- wake-9a6c7b02ec55: queued 20:59:08.892Z; codex claimed 20:59:27.333 and launched pid 19940 20:59:27.401; wake.retry to opencode 21:07:27.279 ("previous adapter process exited; trying fallback"); opencode claimed 21:30:23.323 and launched pid 25896 21:30:23.378 (this review). One wake.queued, two launches; queue-to-final-launch ~31m14s. Matches the late-fallback-drain class on issue-84c584957e65.

## Duplicate flood (the issue's own risk already realized)
- As of this review there are 367 nonterminal "Wait over budget" build-friction issues, including 324 for game-dll-build at game_build (299 in_review, 1 assigned). build_friction.record_wait_incident keys uniqueness on wait_id, which embeds the per-attempt start time, so every >60s full build mints another issue even when kind/stage/reason are identical (build_friction.py:132-169; dev-loop.py:3907-3932). The flat 60s budget is also below this build's 244.9s natural wall time.

## Conclusion / next
- Confirmed genuine over-budget wait with a healthy, successful build; true positive but low-value noise at a flat 60s budget. No duplicate issue filed. No source fix claimed here.
- Smallest next checks: (a) dedupe/scale the budget by kind+stage or start the clock at first compile progress (issue-9a4503f6ed68 / issue-136d4553ff92); (b) record the in-flight attempt id/generation and a readable stage summary instead of last-published build_id plus a reason tail (issue-9a4503f6ed68 / issue-6e08d89b55e3); (c) write wait.over_budget/reviewer-wake even when the journal path is unavailable (issue-6e2d7b91e7d9); (d) drain the fallback adapter promptly (issue-84c584957e65).
- Confidence: high (pinned attempt summary + resource sidecar, issue row, wake ledger).
