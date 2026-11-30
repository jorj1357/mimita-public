# issue-4409099b6172: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (needs-action)

### 2026-11-22T02:22:55.440Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (review of wait occurrence, no code edits)

VERDICT: needs-action (record is complete; wait-budget policy produces false positives and duplicate issues).

1) This occurrence was a NORMAL build, not a stall.
- Dev-loop journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl:128 (dev-loop.wait.over_budget) and :127 (dev-loop.wait.reviewer-wake) captured wait_id game-dll-build:2026-11-22T01:38:41.090Z, stage game_build, reason manifest_snapshot started 01:39:07.819Z (23.797s into the attempt), elapsed 60.827s vs budget 60.0s, request_ids [auto-6, 2026-11-22T01:33:15.324Z-b394e61b].
- The build attempt game-dll-20261122T013844014631Z-d09614 SUCCEEDED: generation 440, revision 7e7b5f25b5b9038a9df66a27c961754310d0877221dc1d2decbf7624d4a20fbd, published 2026-11-22T01:47:28.442Z (.dev/build-timings/game-dll-20261122T013844014631Z-d09614.json success=true).
- Measured phase costs: total 524.297s, worker 263.515s, changed_source_preflight 111.719s, compile 70.766s wall (708.320s summed over 10 jobs), link 55.281s, object_cache_scan 19.922s. Slowest TU npc.cpp = 110.879s.
=> changed_source_preflight alone (111.7s) and npc.cpp compile alone (110.9s) each exceed the 60s budget. Every real DLL build that touches npc.cpp or runs changed-source preflight will trip this wait by construction. The wait was ~7.5 minutes of normal build before a successful publish, not a hang.

2) The noisy-wait-policy duplicate-issue risk is realized.
- record_wait_incident (devscripts/build_friction.py:131-146) keys uniqueness on wait_id, and dev-loop.py:3525 derives wait_id as game-dll-build:<started_utc>, i.e. one NEW issue per build attempt. There are currently about 50 open build-friction issues with the identical title Wait over budget: game-dll-build at game_build (e.g. issue-44d82d8626ad, issue-a1eebc340521, issue-585ca55b5bb8, issue-9306252422c4, issue-00d61cbc12a2, plus this one). Each also woke a reviewer.
- This is by design per the build_friction.py docstring (a new wait gets another issue even when stage and reason are identical) and is the documented risk on this issue.

3) Acceptance check for this occurrence: PARTIAL.
- wait_id, stage, reason, elapsed, evidence, and reviewer wake: PASS (wake queued exactly once via dev-loop.py:3538-3548 reported_wait_ids guard; issue uniqueness by wait_id at build_friction.py:164-169).
- build/run IDs: PARTIAL. evidence.build_id is the last successful EXE build id (2026-11-21T02:26:50.306117Z), NOT the active game-DLL attempt id. The real attempt id game-dll-20261122T013844014631Z-d09614 appears only inside the free-text reason. generation recorded as 439 while the attempt published generation 440.
- Recommendation: add first-class build_attempt_id (and final generation) to the wait evidence, not only inside reason.

4) Suggested fix (policy; not applied here).
- Make the wait budget stage- and workload-aware instead of a flat 60s (baseline plus expected compile/link/preflight for the changed set), and treat a no_op build differently from a real rebuild.
- Cluster repeat waits by kind and stage within a bounded window and append an occurrence instead of minting a new issue per attempt; keep one reviewer wake per cluster/window.
- Track this under canonical issue-9a4503f6ed68 (owner wake-proof-wait) and coordinate with issue-7d3dcfd7433b; do not create another duplicate wait issue.

Confidence: high (journal event plus build-timings summary directly observed). No source was edited; this review is evidence only.

## Scheduled independent review

### 2026-11-30T07:24:36.546Z — map-environment-editor

A bounded independent review was queued as wake wake-7ec0b21e7bfd after 1083 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-action)

### 2026-11-30T07:28:55.659Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-7ec0b21e7bfd), 2026-11-30T07:2xZ. Read-only: no source edited, no build/test/run started, no close, no proof claimed.

OBSERVED FACTS
1. Readiness is complete: `issue readiness` returns ready=true, score 8/8, missing=[], state in_review, tasks 0. There is no task proof record; the issue's stated proof expectation is "dev-loop wait event plus the issue record and reviewer wake record", not a runtime_proven behavior task.
2. This exact occurrence's raw artifacts are gone. The prior review cites logs/2026-11-22/20261122_011031/dev-loop/events.jsonl:127-128 and .dev/build-timings/game-dll-20261122T013844014631Z-d09614.json. Neither file exists now (Test-Path false for the journal; no 2026-11-22 build-timings file remains). The prior review's numbers (total 524.297s, changed_source_preflight 111.719s, npc.cpp 110.879s, success gen 440) are therefore second-hand excerpts that cannot be re-verified from raw files in this sweep. This is evidence decay, not contradiction.
3. The two policy defects named on 2026-11-22 are unchanged in source: WAIT_ISSUE_SECONDS is a flat 60s default (devscripts/dev-loop.py:114-115), the game-DLL wait_id is per attempt f"game-dll-build:{self.game_build_started_utc}" (dev-loop.py:3912), and uniqueness is by wait_id only (devscripts/build_friction.py:131-140, 164-169). No code change landed for this issue.
4. Fresh same-family recurrence exists today, so this is not a stale-only report. Root run logs/2026-11-30/20261130_063444_01/dev-loop/events.jsonl:104-105 records wait game-dll-build:2026-11-30T06:41:47.631Z firing at 60.847s and creating issue-cb6cafb0c1bf with generation=null and build_id=2026-11-30T06:28:22.944840Z (a prior artifact). Lines 144-145 record the sibling wait ...06:50:38.676Z firing at 60.986s and creating issue-4626f743d9c0. build-wait-reviewer already reviewed issue-cb6cafb0c1bf at 2026-11-30T06:55Z and recorded the identity defect and recurrence; this review does not duplicate that work.
5. The duplicate-issue risk this issue names has grown, not shrunk. `issue list --kind build-friction --limit 5000` currently returns 397 open build-friction issues; 325 are titled exactly "Wait over budget: game-dll-build at game_build" and 364 start with "Wait over budget". Per-attempt issue minting is the dominant build-friction noise source.

ACCEPTANCE FOR THIS OCCURRENCE
- Present: wait_id, kind, stage, reason, elapsed (60.827s vs 60.0s), evidence, request_ids, and a reviewer (build-wait-reviewer); the 2026-11-30 scheduling review confirms one reviewer wake was queued for this occurrence.
- Failing/partial: the issue does not carry the active attempt identity. evidence.build_id=2026-11-21T02:26:50.306117Z is the prior successful EXE build, not the in-flight game-DLL attempt game-dll-20261122T013844014631Z-d09614, and generation=439 while that attempt published generation 440. The acceptance requires build/run IDs, so it is not fully met and the issue cannot be closed on the current record.

INFERENCE / UNCERTAINTY
- Because the raw 2026-11-22 journal and build-timings file were pruned within 8 days, a later cold reviewer cannot independently re-measure this occurrence; the record now depends on the earlier reviewer's excerpts. I treat the recurrence on 2026-11-30 as the durable evidence that the policy still misfires, rather than the 2026-11-22 numbers.
- I did not sample every daemon run, so I cannot attribute the recurrence rate to the flat budget alone versus host load; that correlation is unknown here, not zero.
- The 325/397 counts are a point-in-time snapshot; I did not diff against a fixed prior baseline, so the growth direction versus 2026-11-22 is inferred from the earlier review's ~127 figure, which is unverified.

CONTRARY EVIDENCE
- For this exact occurrence the automation did work end to end: one visible issue plus one reviewer wake. The hook is not inert.
- The flagged 2026-11-22 build genuinely exceeded 60s and then succeeded; this is a noisy-budget false alarm, not a stall detector that failed to fire.

NEXT DISCRIMINATING CHECK (cold-handoff)
- Nothing further can be extracted for the 2026-11-22 occurrence from raw artifacts. Treat it as one member of the wait family already tracked by umbrella issue-d220df93f7cb (owner build-coordinator) and budget/dedupe work issue-7d3dcfd7433b (owner launch-latency-investigation). Do not open another duplicate wait issue.
- When the fix lands, run one multi-TU game-DLL build whose attached note expected_seconds is above 60s and confirm: at most one over-budget record per build_attempt_id; first-class build_attempt_id and final published generation in evidence; one reviewer wake; and a retained build-timings artifact path that still resolves. Then link this issue as resolved-by-canonical rather than closing it on its own.

CONFIDENCE: high on the source lines, pruned-artifact checks, journal rows, and issue counts quoted above (directly observed); medium on the cause attribution to the flat budget alone.
