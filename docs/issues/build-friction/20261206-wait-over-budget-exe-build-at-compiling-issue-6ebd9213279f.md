# issue-6ebd9213279f: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (confirmed)

### 2026-12-06T19:36:44.715Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review by build-wait-reviewer (wake-e6c3ae1d9eba), read-only, 2026-12-06T19:25Z. No source, build, test run, close, or fix performed.

OBSERVED FACTS
1. Occurrence confirmed in run 20261206_185832, journal logs/2026-12-06/20261206_185832/dev-loop/events.jsonl:
   - dev-loop.wait.over_budget DEV_RUNTIME_0cb0ac608b54464699c496275e7454c0 (line 13, written 18:59:38.123Z): wait_id exe-build:5:2026-12-06T18:58:32.726Z, stage compiling, reason "compiling 0/0 [CXX] src\hot-reload\module-host.cpp", elapsed 60.897s, budget 60.0s, started_utc 18:58:32.726Z, build_id 2026-12-06T18:38:57.817489Z, generation 5, source_generation 13, request_ids [], created true.
   - dev-loop.wait.reviewer-wake DEV_RUNTIME_5a215d58858d4057971d7d4462324166 (line 12, 18:59:38.122Z): queued true, adapter codex, wake wake-e6c3ae1d9eba.
   The 60.897s threshold crossed at ~18:59:33.6Z; issue created 18:59:34.328Z; wake queued 18:59:35.164Z; journal lines were written ~4.5s after the crossing (synchronous issue+wake drain in the wait-check path).
2. Exactly-once acceptance: a scan of build-friction issues finds exactly one carrying this wait_id (this issue), and the journal has exactly one over_budget and one reviewer-wake event for it. Exactly one wake.queued event exists for wake-e6c3ae1d9eba (.dev/agent-wake/events.jsonl). The issue record itself is complete (readiness: ready, score 10, missing []).
3. Not a stall: the EXE build completed successfully. dev-loop.build.completed (line 32, 19:03:03.546Z) reports build 2026-12-06T19:03:00.569282Z, duration_seconds 268.209, error "". Attempt exe-build-20261206T135832-9a4fb5ea started 18:58:32.747Z; its resource summary completed 19:03:00.954Z. The build kept running ~208s after the wait tripped and published normally.
4. Budget-below-cost: WAIT_ISSUE_SECONDS is a flat 60s (devscripts/dev-loop.py:116-117). This full EXE build took 268.2s, so a healthy progressing build necessarily crosses the budget. The prior review of issue-7958a43fdd48 measured EXE attempt durations median 8.8s / max 268.2s over 216 samples.
5. Resource context (correlation only): 259x1s samples, mean host CPU 96.498%, peak 100.0%, minimum available memory 1,432,227,840 B (~1.43 GB). runtime_alignment is unavailable and there is no matched pre-build baseline, so host pressure is not a proven cause of the duration.
6. Provenance defect (reproduces): evidence.build_id is 2026-12-06T18:38:57.817489Z, the previous published EXE build (dev-loop.build.completed at 18:39:01.386Z in run 20261206_183650), not the in-flight attempt exe-build-20261206T135832-9a4fb5ea; request_ids is [] and there is no run_id. dev-loop.py:3907-3911 uses self.latest_build and the active request ids. This leaves acceptance item "build/run IDs" partially unmet. Tracked at issue-9a4503f6ed68 (review item 3).
7. Reason field unreadable (family of issue-6e08d89b55e3): "compiling 0/0" comes from dev-loop.py:4135-4140, which defaults compiled/total to 0 when the progress payload lacks counts. The prior occurrence showed "2/45"; this one shows "0/0", so the form varies.
8. Wake dispatch late (issue-84c584957e65): wake.queued 18:59:35.164Z; first launch 18:59:38.064Z (codex); wake.retry 19:20:12.700Z ("stale launched request recovered by scheduler"); opencode adapter selected 19:20:17.936Z ("opencode adapter target selected for GUI visibility") and launched 19:20:17.958Z. The request file ends with adapter opencode, attempts 2. Queue-to-working-adapter is 20m43s, well over the <=5 min target.
9. Per-attempt duplication is by design (wait_id embeds the attempt start): the coordinator holds 87 "Wait over budget:*" issues. Aggregate noise is tracked at issue-9a4503f6ed68; within this wait there was no second scan.

INFERENCE / UNCERTAINTY
- This is a true positive of "wait exceeded 60s", not evidence of a hung or anomalous build: it was progressing and finished in 268.2s.
- How much of 268.2s is compile cost versus host contention from concurrent agents is unknown without a matched baseline. During the build source_generation moved 5 -> 26 (source_changed_during_build true) with hot.build.plan events every few seconds, so other agents were editing concurrently.

CONTRARY EVIDENCE
- The wait record, single issue, and single wake request are all correct; no duplicate issue or duplicate queue entry was produced for this wait_id.
- The build succeeded, so the wait did not mask a failure.

NEXT DISCRIMINATING CHECK
- Make the budget stage/kind-aware or raise it above measured full-rebuild cost, then verify one full EXE build produces no issue while a genuinely stalled stage still does (consolidate in issue-9a4503f6ed68; do not open another).
- Record the in-flight attempt id and run id in the wait payload (dev-loop.py:3907-3911) and verify the next wait issue carries exe-build-<...> plus the run id.
- Drain the wake fallback immediately when the primary adapter exits; target queue-to-session under 5 minutes (issue-84c584957e65).

PROOF STATUS
- No behavior proof task exists for this issue. Its proof expectation ("Dev-loop wait event plus the issue record and reviewer wake record") is satisfied by the two journal events, the single issue, and the single wake request. No runtime behavior proof applies.
