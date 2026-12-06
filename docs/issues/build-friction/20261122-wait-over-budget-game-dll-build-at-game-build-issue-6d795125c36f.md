# issue-6d795125c36f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T06:24:27.851Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Wait occurrence reviewed from pinned markers/journals (no source edits, no build, no run).

Identity: wait_id game-dll-build:2026-11-22T05:52:23.994Z, kind game-dll-build, stage game_build, elapsed 60.848s vs 60.0s budget, recorded 2026-11-22T05:53:24.882Z, request_ids [auto-3], source_generation 3.

In-flight attempt: game-dll-20261122T055224056464Z-80d87f (started 2026-11-22T05:52:24.057Z, 63ms after the wait start), generation 462, revision 16292a5, changed path src/npc/npc-navigator.cpp, build note 408af55ca1dc. It SUCCEEDED: completed 05:54:05.767Z, total 101.696s, worker 73.37s. Not wedged and not a hang.

Timeline at the 60.848s deadline (about 05:53:24.9): changed_source_preflight was running (05:52:53.265Z to 05:53:28.877Z, 35.6s incl. npc-navigator.cpp 35.34s); object_cache_scan, compile (2.51s), and link (gnu_linker 24.50s) followed before publish. Progress was continuous.

First divergence: the flat 60s WAIT_ISSUE_SECONDS (devscripts/dev-loop.py:109) is below normal whole-game DLL cost; check_wait_budget (devscripts/dev-loop.py:3520-3536) ages from game_build_started_utc, so any healthy build over 60s files an issue. Corpus .dev/build-timings/game-dll-*.json (n=199): p50 131.9s, p75 359.9s, p90 991.7s, p95 1914.5s; 127/199 (63.8 percent) exceed 60s. A 60s issue threshold guarantees one issue per build.

Attribution defect (persists): recorded evidence carries generation 459 and build_id 2026-11-22T02:37:06.972018Z (the previously published EXE/artifact), while the in-flight attempt was generation 462. self.game_build_generation lags the active attempt at trip time. source_generation 3 is correct. Set related_build to game-dll-20261122T055224056464Z-80d87f.

Recurrence: brain holds 101 build-friction issues; 75 non-closed issues share the exact title Wait over budget: game-dll-build at game_build (58 in_review, 17 new). record_wait_incident (devscripts/build_friction.py:131-169) dedupes only by exact wait_id, and wait_id embeds the start timestamp, so every >60s build creates a new issue.

Spec alignment: docs/specs/dev-loop/change-to-evidence-latency.md:122-127 mandates one issue plus one reviewer wake per exact wait occurrence and names wait_id as the dedupe key, so per-occurrence issue creation is currently spec-conforming; the noise follows from the uncalibrated 60s budget and lack of a signature-level canonical issue.

Wake delivery: wake-bc97cbbd190e created 05:53:26.641Z, claimed/launched 06:07:25.095Z/06:07:25.131Z (adapter opencode, attempts 2), about 14 min late. Detection and queueing were correct; delivery lagged.

Verdict: not-wedged-policy-miscalibrated. No code fix claimed here. Recommended separate work: measured per-stage budgets from .dev/build-timings, signature-based canonical accumulation for repeated same-stage waits, and fixing game_build_generation attribution to the active attempt.

## Context

### 2026-11-22T06:24:48.200Z — build-wait-reviewer

related_build: game-dll-20261122T055224056464Z-80d87f
evidence: {'text': 'Attribution: in-flight attempt generation 462 succeeded in 101.696s (worker 73.37s); evidence recorded generation 459/build_id 2026-11-22T02:37:06.972018Z was stale. Timing corpus n=199 p50=131.9s; 63.8% over 60s. 75 non-closed duplicate-title wait issues.'}

## Scheduled independent review

### 2026-12-06T18:58:22.744Z — wait-build-1071

A bounded independent review was queued as wake wake-96320a9a4c0d after 1559 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (not-wedged-policy-miscalibrated)

### 2026-12-06T19:09:46.684Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded re-review by issue-review-sweeper (wake-96320a9a4c0d, 2026-12-06). Read-only: no source edit, no build, no run, no fix claimed.

OBSERVED FACTS
- Readiness: ready (score 10), state in_review, 0 tasks, no proof task attached. Acceptance and proof expectation unchanged. The review wake was queued exactly once and delivered: .dev/agent-wake/events.jsonl shows wake-96320a9a4c0d queued -> adapter -> claimed 2026-12-06T18:58:24.078Z -> launched -> session ses_db34745f6ffeBC5lHPDyUM51GT. The original occurrence wake wake-bc97cbbd190e is also recorded queued/claimed/launched (adapter codex), matching the prior review.
- Latest whole-game attempt: game-dll-20261206T184542777284Z-53d5a7, generation 1071, published 2026-12-06T18:54:56Z, revision c018c6b. .dev/build-timings/game-dll-20261206T184542777284Z-53d5a7.json: success true, total_seconds 552.695 (timings wall 554.104), compile_seconds 526.812, changed_source_preflight 36.449, object_scan 6.993, link 9.367, 60 TUs compiled from a one-file change (src/audio/music-manager.cpp). This attempt is 9.2x the 60 s budget, and preflight+scan alone (~43.4 s) consume most of it before any compile.
- In that attempt worker capacity oscillated 1..6 (reason host_saturated_aggressive_jobs, then memory_aware_jobs); sampled available RAM fell to 648.1 MB at 18:49:13Z with CPU 95-100%. Progress was continuous; the attempt succeeded.
- Timing corpus .dev/build-timings/game-dll-*.json (n=534 attempts with total_seconds>0): p50 45.1 s, p75 144.2 s, p90 409.1 s, p95 695.0 s; 223/534 (41.8%) exceed 60 s.
- The wait hook is still firing today: dev-loop.wait.over_budget appears in runs 20261206_170635 (x2), 20261206_183650, 20261206_183901 and 20261206_185832. Examples: exe-build:5:2026-12-06T18:36:50.884Z elapsed 60.289/60 s while compiling 2/45 src/hot-reload/quick-hit-debug-visual.cpp; exe-build:5:2026-12-06T18:58:32.726Z elapsed 60.897/60 s while compiling 0/0 src/hot-reload/module-host.cpp.
- Duplicate accumulation: 385 non-closed coordinator issues share the exact title "Wait over budget: game-dll-build at game_build" (354 in_review, 30 new, 1 assigned) out of 475 build-friction issues. The 2026-11-22 review recorded 75 non-closed; issue-9a4503f6ed68 later recorded 371. Growth continues.
- Source state: WAIT_ISSUE_SECONDS is now env-overridable (devscripts/dev-loop.py:115-116, default 60; check_wait_budget at :3885). The spec still requires one issue plus one reviewer wake per exact wait occurrence with wait_id as dedupe key (docs/specs/dev-loop/change-to-evidence-latency.md:122-127).
- Linked build artifact game-dll-20261122T055224056464Z-80d87f is no longer under .dev/build-timings (pruned; 1289 timing files remain). Its numbers survive only in this issue text: an evidence-retention limit, not a contradiction.

INFERENCE / UNCERTAINTY
- High confidence: the flat 60 s budget is structurally below whole-game DLL cost, so healthy builds trip it and per-wait_id dedupe mints one issue+wake per attempt. This is a policy-calibration defect, not a wedged build.
- Medium confidence: the duplicate backlog will keep growing at the current build rate until the budget is stage/workload-aware or issues coalesce by signature. I did not compute a daily creation rate.
- Unknown: how many of the 385 are genuine no-progress stalls vs healthy long builds. I sampled the latest attempt and today's events only; the corpus p75/p90 suggests mostly healthy-cost crossings, but that is inference, not classification.
- Corpus comparability caveat: the 2026-11-22 review's n=199 p50 131.9 s is not like-for-like with today's n=534 p50 45.1 s (pruning and corpus composition differ); the upper percentiles, not p50, are the robust comparison.

CONTRARY EVIDENCE
- Within a single wait_id the dedupe works (no minute-by-minute duplicates), and the wait hook does queue exactly one reviewer wake per occurrence. Nothing found that contradicts the prior not-wedged attribution; no evidence the issue is fixed or obsolete.

NEXT DISCRIMINATING CHECK
- Classify the next 50 wait occurrences instead of arguing from anecdotes: record progress_age_seconds (time since the attempt's last progress/worker-capacity event), available RAM and capacity at trip time; report healthy-progress (<120 s), resource-gated and no-progress (>=600 s) shares. Decision rule: if no-progress is <5% raise/coalesce the budget; if >=20% keep a separate stall alert. Proposal appended to issue-9a4503f6ed68.
