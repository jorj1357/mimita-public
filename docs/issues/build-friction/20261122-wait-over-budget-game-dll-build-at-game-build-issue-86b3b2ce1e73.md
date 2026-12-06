# issue-86b3b2ce1e73: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-22T06:58:45.207Z — build-wait-reviewer

related_build: game-dll-20261122T063800517650Z-620bf4

## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T06:59:14.572Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Wait occurrence reviewed from pinned markers/journals (no source edits, no build, no run).

Identity: wait_id game-dll-build:2026-11-22T06:38:00.446Z, kind game-dll-build, stage game_build, elapsed 61.153s vs 60.0s budget, recorded 2026-11-22T06:39:01.658Z, request_ids [auto-3], source_generation 3.

In-flight attempt: game-dll-20261122T063800517650Z-620bf4 (started 2026-11-22T06:38:00.517Z, 71ms after the wait start), generation 468, revision 7e002aca, changed src/npc/npc-navigator.cpp, build note b0cfb5d53647. It SUCCEEDED: build.completed 2026-11-22T06:39:15.155Z, total 74.608s. Not wedged and not a hang.

Timeline at the 61s deadline (about 06:39:01.6): link.gnu_linker was running (06:38:57.439 to 06:39:13.485, 16.05s). Progress stayed continuous: codegen 2.1s, manifest_snapshot 9.5s, snapshot_prune 6.2s, worker launch 2.1s, changed_source_preflight 20.5s, object_cache_scan 5.3s, compile 1.0s, link 16.5s, coherence_validation 0.9s, publish 0.5s.

First divergence: the flat 60s WAIT_ISSUE_SECONDS (devscripts/dev-loop.py:109) sits below normal whole-game DLL cost; check_wait_budget (devscripts/dev-loop.py:3520-3536) ages from game_build_started_utc, so any healthy build over 60s files an issue. Same conclusion as issue-6d795125c36f. No per-build regression is present here; this attempt was healthy.

Attribution defect (persists): evidence records generation 467 and build_id 2026-11-22T02:37:06.972018Z (previously published EXE artifact) while the in-flight attempt was generation 468 / game-dll-20261122T063800517650Z-620bf4. source_generation 3 is correct. related_build is now set to the in-flight attempt.

Reason field corruption (new observation): evidence.reason is a truncated tail of a translation_unit progress record (6494.473, build_attempt_id...) instead of a phase description, unlike sibling issues that carry [GAME BUILD] revision=... . The wait reason should name the active phase (here link.gnu_linker).

Recurrence: non-closed siblings with the identical title were created minutes apart (issue-c481f05923e4 at 06:34:11, issue-61edee02549f at 06:46:09, issue-9c77739954f9 at 06:52:24). record_wait_incident (devscripts/build_friction.py:131-169) dedupes only by exact wait_id, and wait_id embeds the start timestamp, so every >60s build creates a new issue, as documented in issue-6d795125c36f.

Spec alignment: docs/specs/dev-loop/change-to-evidence-latency.md mandates one issue plus one reviewer wake per exact wait occurrence and names wait_id as the dedupe key, so this per-occurrence issue is spec-conforming; the noise follows from the uncalibrated 60s budget.

Wake delivery: wake-9d90929819fc created 2026-11-22T06:39:03.173Z, claimed/launched 2026-11-22T06:47:18.120Z/06:47:18.165Z (adapter opencode), about 496s from wait detection to launch.

Verdict: not-wedged-policy-miscalibrated. No code fix claimed here. Recommended separate work already tracked: measured per-stage budgets from .dev/build-timings, signature-based canonical accumulation for repeated same-stage waits, and fixing game_build_generation/build_id attribution plus the truncated reason field.

## Scheduled independent review

### 2026-12-06T22:11:08.905Z — runtime-verification-goal

A bounded independent review was queued as wake wake-0b7f6a2e818e after 1605 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (not-wedged-policy-miscalibrated)

### 2026-12-06T22:37:26.834Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded re-review by issue-review-sweeper (wake-0b7f6a2e818e, 2026-12-06). Read-only: no source edit, no build, no run, no fix claimed.

OBSERVED FACTS
1. Readiness: ready (score 10), state in_review, 0 tasks, no proof task attached to this issue. The review wake was queued 2026-12-06T22:11:08.886Z, claimed 22:11:09.735Z and launched with adapter opencode (.dev/agent-wake/events.jsonl). The 22:11:08.905Z scheduling note is not evidence that the issue is fixed.
2. Original occurrence cannot be re-verified independently: .dev/build-timings holds 2685 files and none matches 20261122; there is no logs/2026-11-22 directory and the dev-loop journal is pruned. The only surviving record is this issue's evidence text (elapsed 61.153 s vs 60 s budget, wait_id game-dll-build:2026-11-22T06:38:00.446Z, recorded generation 467, build_id 2026-11-22T02:37:06.972018Z). The prior review's attempt identity (game-dll-20261122T063800517650Z-620bf4, generation 468, succeeded in 74.608 s) can no longer be checked against artifacts. This is an evidence-retention limit, not a contradiction.
3. Wake delivery for the original occurrence is not clean: wake-9d90929819fc was queued 06:39:03Z, claimed+launched with codex 06:39:04Z, retried to opencode 06:42:05Z ("previous adapter process exited"), claimed+launched opencode 06:47:18Z, and ended in wake.failed 07:09:34Z ("adapter process exited"). The review itself was created 06:59:14Z, so the work was delivered while the wake ledger ended in a failed state. The prior review recorded the launch timing but not the terminal failed state.
4. Policy unchanged: WAIT_ISSUE_SECONDS defaults to 60 and is env-overridable (devscripts/dev-loop.py:116-117); check_wait_budget ages the whole-game build from game_build_started_utc (:4064-4067); wait_id embeds that start timestamp (:4069); dedupe matches only the exact wait_id (devscripts/build_friction.py:132-141; the docstring at :145-149 states a new wait gets another issue).
5. Recurrence: the store now holds 395 non-closed issues titled "Wait over budget: game-dll-build at game_build" (limit-600 query), up from 75 when this issue was reviewed on 2026-11-22 and 385 at the 19:09Z re-review of issue-6d795125c36f. None are closed.
6. The two secondary defects named by the prior review persist, with a current example. issue-85f5c3be6956 (created 2026-12-06T21:12:12Z, wait_id game-dll-build:2026-12-06T21:11:11.949Z, elapsed 60.04 s) records generation 1082 and build_id 2026-12-06T19:03:00.569282Z, while the in-flight attempt was game-dll-20261206T211112080585Z-042bb5 (generation 1084, succeeded, total 74.11 s per .dev/build-timings). Its reason is a truncated JSON tail ("93.77,\"build_attempt_id\":...") instead of a phase.
7. Exact owners of those defects (source read, no edit): reason = dev-loop.py:3241 `detail = line.rstrip()[-240:]` -> :3271 game_build_detail -> :4072 reason. Attribution = game_build_generation is assigned only at terminal result (:3433), and latest_build is the last published artifact (:1514, :4347), so both lag the active attempt at trip time.
8. The 74.11 s attempt exceeded the 60 s budget by 14.11 s and was healthy/successful.

INFERENCE / UNCERTAINTY
- High confidence: this occurrence matches the prior verdict (healthy build crossing a flat threshold); the condition is not fixed and continues to mint issues and wakes.
- High confidence: the reason and identity defects are still live today; the code paths above are the first divergence for each.
- Unknown: the healthy-vs-stall split across the 395 open issues. I did not classify them; the existing proposal on issue-9a4503f6ed68 covers that measurement.
- Unknown: whether wake.failed is a state-accounting defect or intended adapter-exit semantics; the events show work delivered before the failed terminal record but do not explain the state machine's intent.

CONTRARY EVIDENCE
- Within one wait_id the dedupe works (one issue per exact occurrence), and the hook queues exactly one reviewer wake per occurrence. The prior review reports the original attempt succeeded. Nothing found indicates the issue is fixed, obsolete or a wedged build; the noise is policy calibration plus evidence-quality defects.

NEXT DISCRIMINATING CHECK
- On the next occurrence, verify the wait issue records the in-flight attempt id/generation and a phase label rather than a JSON tail. A correct record would show the defect is fixed; a stale record like issue-85f5c3be6956 shows it is not. Budget changes should wait for the 50-occurrence healthy-vs-stall classification already proposed.

Verdict: not-wedged-policy-miscalibrated (same as prior, now with current recurrence and defect evidence).
