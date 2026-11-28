# issue-44d82d8626ad: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-21T22:24:00.016Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: confirmed — the wait is a real, expected-duration build, not a stalled or wedged build.

Reproduction confirmed at the pinned occurrence:
- wait_id game-dll-build:2026-11-21T21:56:52.660Z fired at elapsed 60.294s while attempt game-dll-20261121T215653845698Z-0e52c1 was still in codegen (reason: codegen:packet_registry_codegen.py started, elapsed_ms 10617.5).
- That attempt: started 21:56:53.845Z, completed 22:03:11.439Z, total_seconds=377.503, success=true, no_op=true.
- Timeline .dev/build-timings/game-dll-20261121T215653845698Z-0e52c1.jsonl: resident_state_codegen 8.389s, packet_registry_codegen 102.887s, manifest_snapshot 153.203s, manifest_validation 1.937s, source_snapshot 68.079s, then worker no_op phase 5.826ms. The 60s budget expires inside packet_registry_codegen, long before any build can finish.

Normal latency, not anomaly:
- Recent game-DLL attempts all exceed 60s: d501fb worker_total_seconds=359.611 (compile 76.94s/12 files, link 61.718s), 0e52c1 total_seconds=377.503, 729a42 build.failed at 321.428s.

Root causes:
1. Single fixed budget. WAIT_ISSUE_SECONDS is 60s (devscripts/dev-loop.py:108-109) and is applied to the game-dll-build wait (devscripts/dev-loop.py:3391-3407). Every normal build is over budget. This is the issue's stated risk "a noisy wait policy could create duplicate friction issues": there are currently 45 open build-friction issues titled "Wait over budget: game-dll-build at game_build" (28 in_review, 17 new).
2. No-op short-circuit runs after the pre-worker pipeline. devscripts/dev_loop/game_build.py:617-692 runs both codegen scripts, manifest_snapshot, and source_snapshot before the worker; no_op is only derived at lines 779/809. 0e52c1 (request auto-1) was a duplicate after d501fb published generation 433 at 21:56:51Z, yet it spent 377s redoing snapshots to conclude no_op.
3. Coarse stage label. stage is hardcoded "game_build" (devscripts/dev-loop.py:3398); the real stage only appears in reason, so all 45 issues share one title. state.json also shows request churn: auto-1..auto-17 with most "superseded", auto-2 failed, source_generation 17.

Acceptance check: wait_id, stage, reason, elapsed, generation, request_ids, budget_seconds, and build_attempt_id (in reason) are present, and exactly one reviewer wake was queued for this wait (this session). Recording acceptance is met; the policy is firing on expected latency.

Recommended fix (not applied; review-only, claim separately):
1. Use a per-kind/stage budget derived from measured baseline (game-dll-build p95 is ~370-400s) or a progress-based rule that flags only when no new stage event arrives for N seconds.
2. Detect an already-published/no-op revision before codegen/manifest/source snapshot so a duplicate request returns in milliseconds.
3. Set stage from the active GAME_STAGE (e.g. codegen:packet_registry_codegen.py) so occurrences are distinguishable.
4. Deduplicate queued auto-N requests for the same revision to cut superseded/no-op churn.

Confidence: high. Evidence is the pinned attempt summary + timeline and .dev/state.json request log.

## Assignment

### 2026-11-28T21:57:48.260Z — cpu-investigation

Owner: cpu-investigation

## Scheduled independent review

### 2026-11-28T22:02:24.794Z — build-wait-reviewer

A bounded independent review was queued as wake wake-0b83c39680f0 after 938 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurrence)

### 2026-11-28T22:05:14.208Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded re-review by issue-review-sweeper (wake-0b83c39680f0), read-only, 2026-11-28. No source edit, build, close, or fix claimed.

OBSERVED FACTS
1. Readiness/proof: issue readiness returns ready=true, score 8, state=in_review, missing=[], tasks=0. proof status has no task record for this issue, so there is no runtime_proven claim; the proof expectation (dev-loop wait event + issue record + reviewer wake) is satisfied only by the persisted issue evidence and the 2026-11-21 build-wait-reviewer review, not by fresh evidence.
2. The pinned 11/21 artifact has been pruned: .dev/build-timings/game-dll-20261121T215653845698Z-0e52c1.jsonl does not exist now (Test-Path False). The phase detail in review id 68 therefore cannot be re-derived; only the persisted review text and issue evidence JSON survive.
3. Policy is unchanged in current source: flat budget WAIT_ISSUE_SECONDS = max(10, env MIMITA_WAIT_ISSUE_SECONDS or 60) at devscripts/dev-loop.py:114-115; game-DLL stage is hardcoded "game_build" at devscripts/dev-loop.py:3911; record_wait_incident dedupes only by exact wait_id at devscripts/build_friction.py:131-140 and 143-200, and wait_id embeds each attempt's start time, so every new attempt mints a new issue.
4. Duplicate flood continues: of the 100 most recent coordinator issues, 33 are titled "Wait over budget: game-dll-build at game_build" (32 in_review, 1 new); 16 were created on 2026-11-28 alone, latest issue-ab9f665664c4 (21:54:18Z) still state=new.
5. Fresh latency: of the last 11 completed game-DLL attempts in .dev/build-timings (2026-11-28), 6 ran >=60 s (72.0, 115.5, 124.7, 131.3, 169.9, 568.9) and 5 ran <60 s (4.9 no_op, 24.8 no_op, 34.5, 46.0, 59.1). Attempt game-dll-20261128T215317795141Z-eb3629 (gen 836) completed success/no_op=false in 568.906 s, and its wait issue ab9f fired at 60.274 s (~508 s before completion). Attempt 686e0f (gen 835) completed in 72.044 s and its wait issue 0d3d60f69a52 fired at 60.668 s (~11.4 s before completion).

INFERENCE / UNCERTAINTY
- Inferred: detect -> one issue -> one wake per wait_id is still working; the remaining defect is policy (a flat 60 s threshold below the median end-to-end increment build) plus per-attempt issue minting, not a broken hook.
- For eb3629 the recorded stage rows end at codegen:packet_registry_codegen.py (3517 ms) before build.completed at 568906 ms, so the threshold fired inside the worker phase; the compile-vs-link split is unknown to me because I did not read its postmortem.
- Whether ab9f's reviewer wake has actually run is unknown; it is still state=new ~8 min after creation. That is consistent with the tracked wake-latency defect issue-84c584957e65 but not attributed by this review.
- The prior review's "p95 ~370-400 s" is stale for current samples; the distribution is bimodal (cheap increments and no-ops under 60 s vs full attempts over 100 s), so one static number is the wrong shape.

CONTRARY EVIDENCE
- Cheap attempts are now much faster than the 11/21 no-op: c101f7 was no_op in 4.9 s and d0959d was no_op in 24.8 s, versus the 377 s no-op in the original incident. The no-op short-circuit recommended in review id 68 appears materially improved for these attempts.
- Not every over-budget wait is far over: 686e0f finished ~11.4 s after its threshold, so "60 s is always noise" is too strong; a progress-based rule might still legitimately flag it.

NEXT DISCRIMINATING CHECK
- Classify the last 20 completed game-DLL attempt postmortems into compile/link/pipeline seconds and compare p50/p95 per kind. This decides per-kind static budget vs progress-based stall detection and tests whether the bimodal split is explained by changed-source count.
- Cheapest safe policy experiment (owner cpu-investigation / build-runtime-subagents, not this sweep): in devscripts/quality/test_build_friction.py, feed two synthetic wait payloads that share build_attempt_id/revision but differ only in wait_id and assert one issue plus two occurrences. If that passes, the live target is <=1 new same-title game-DLL wait issue/day (from 16 on 2026-11-28) with every wait still recorded.

Cross-link: recurrence and wake attribution are also discussed on issue-9a4503f6ed68; reason-field truncation is tracked on issue-6e08d89b55e3.
