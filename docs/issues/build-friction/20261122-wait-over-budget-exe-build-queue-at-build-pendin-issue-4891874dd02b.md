# issue-4891874dd02b: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## Context

### 2026-11-22T02:12:24.888Z — build-wait-reviewer

related_build: 2026-11-21T02:26:50.306117Z
related_run: 20261122_011031

## Review (reviewed)

### 2026-11-22T02:14:28.847Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent build-wait review (build-wait-reviewer, read-only). Verified against the exact run journal; no source edits, no build, no second loop.

OBSERVED FACTS
- Wait occurrence confirmed in logs/2026-11-22/20261122_011031/dev-loop/events.jsonl:
  - line 106 dev-loop.wait.reviewer-wake, wait_id exe-build-queue:42402.296, issue issue-4891874dd02b, wake queued=true, adapter=codex, wall_time 2026-11-22T01:35:05.885Z.
  - line 107 dev-loop.wait.over_budget, kind exe-build-queue, stage build_pending, elapsed 60.922s vs budget 60.0s, reason "idle; waiting for a source change or explicit build/launch request", build_id 2026-11-21T02:26:50.306117Z, generation 6, source_generation 6, request_ids ["2026-11-22T01:33:57.208Z-bc836913"], created=true, wall_time 2026-11-22T01:35:05.886Z.
- Dedupe held for this wait_id: exactly one over_budget event, one issue, and one reviewer wake. Only this wait_id's two events carry it.
- related_build and related_run were empty and the evidence carried no run id; this review filled related_build=2026-11-21T02:26:50.306117Z and related_run=20261122_011031 via issue context.

FIRST DIVERGENCE (root cause of the wait)
- The EXE build was requested, not idle. Control event line 104 records action=build, request_id=2026-11-22T01:33:57.208Z-bc836913, requested_by=cpu-build-efficiency, status=accepted, wall_time 2026-11-22T01:33:58.643Z. queue_build_request (devscripts/dev-loop.py:2726-2750) added the request and set build_pending=True.
- start_build_worker (devscripts/dev-loop.py:3658-3663) returns immediately while self.game_build_worker is not None. A game-DLL build worker was active continuously across this window: attempts game-dll-20261122T012524059314Z-64e10a, -6abdff, then -d09614 (stage events from ~01:25:39 to compile start 01:42:41), and generation 440 published at 2026-11-22T01:47:28.618Z (ready.json).
- The queued EXE build only reached stage setup at 2026-11-22T01:47:30.748Z (event 155, exe-build:6, started_utc 2026-11-22T01:47:30.748Z), i.e. ~13.5 minutes after the accepted request and ~2s after the game-DLL generation 440 publication. This is EXE-build starvation behind the game-DLL worker, not an idle queue.

DIAGNOSTIC DEFECT
- The reported reason is the constructor default "idle; waiting for a source change or explicit build/launch request" (devscripts/dev-loop.py:1389-1391). queue_build_request sets build_pending but never updates last_message or active_build_detail, and the game_build_worker guard returns without recording the blocker. The wait reason therefore mislabels an actively-requested EXE build as idle and hides the real blocker (an in-flight game-DLL build).

ACCEPTANCE ASSESSMENT
- Required wait fields, evidence, one issue, and exactly one reviewer wake are present. Build id is present; the run id was missing from the record and is now linked. Issue mechanics pass.
- The underlying 13.5-minute EXE-build starvation is a separate build-friction/code defect and is not fixed by this review. It recurs across many duplicate "exe-build-queue at build_pending" issues in the brain. I added this as an occurrence here rather than opening another duplicate.

SUGGESTED FIX (needs human approval; claim separately, do not treat as done)
- In start_build_worker, when game_build_worker is active, set active_build_detail/last_message to state the queued EXE request id(s) and the blocking game-DLL attempt id, so the wait reason is truthful.
- Decide policy per docs/specs/dev-loop/agent-lanes-build-authority.md: "One EXE build runs at a time" constrains EXE builds, while game-DLL builds may run concurrently within CPU/memory limits. Either allow a queued EXE build to proceed alongside the game-DLL worker within measured limits, or explicitly document and surface the mutual exclusion so the wait is understood as policy, not idle.
- Carry run_id into the wait evidence so every over-budget wait issue satisfies the build/run-id acceptance directly.

UNCERTAINTY
- I did not measure whether concurrent EXE + game-DLL builds would exceed CPU/memory limits or contend on the object cache; that decision needs a measured trial. No source, build, or run was changed here.

## Agent suggestion

### 2026-11-22T02:15:04.026Z — build-wait-reviewer

﻿Fix proposal (separate claim, human approval): EXE-build starvation + misleading queue reason. Evidence in review id 90 on this issue. start_build_worker (devscripts/dev-loop.py:3658-3663) returns while a game-DLL worker is active and records no blocker, so request 2026-11-22T01:33:57.208Z-bc836913 waited ~13.5 min and the reason stayed the constructor default "idle; waiting for a source change or explicit build/launch request" (dev-loop.py:1389-1391). Smallest safe fix: when game_build_worker is active, set active_build_detail/last_message to the queued EXE request id(s) and blocking game-DLL attempt id. Then decide, per docs/specs/dev-loop/agent-lanes-build-authority.md, whether a queued EXE build may run alongside the game-DLL worker within measured CPU/memory limits or stays mutually exclusive; document the choice. Also carry run_id into the wait evidence. No source changed by the reviewer.

## Scheduled independent review

### 2026-11-30T06:34:47.755Z — codex-relational-universe-spec

A bounded independent review was queued as wake wake-5644bfaebdce after 1074 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reviewed-no-new-exe-queue-sample-defect-migrated)

### 2026-11-30T06:44:02.064Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-5644bfaebdce), read-only, 2026-11-30. No source edit, no build, no close, no fix claimed.

READINESS / PROOF STATUS
- issue readiness: ready=true, score 8/8, missing=[]; state=in_review; 0 tasks.
- This is a build-friction issue. Its proof expectation is the dev-loop wait event plus the issue record and reviewer-wake record, not runtime behavior. There is no proof-ledger task on this issue, so no build/DLL/run proof is owed or present.
- The doc carries a scheduled-review entry (codex-relational-universe-spec, 2026-11-30T06:34:47Z). That entry only records that this review was queued; it is not evidence of a fix.

OBSERVED FACTS (durable issue/record evidence)
- Recorded wait: wait_id exe-build-queue:42402.296, kind exe-build-queue, stage build_pending, elapsed 60.922s vs budget 60.0s, build_id 2026-11-21T02:26:50.306117Z, generation 6, request_ids ['2026-11-22T01:33:57.208Z-bc836913'], related_run 20261122_011031.
- Exactly one reviewer review (id 90) and one reviewer wake are referenced; no duplicate issue is indicated for this wait_id.
- The original journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl no longer exists (logs/2026-11-22 is absent; journal pruning). The prior review's line-level facts therefore cannot be re-derived now. The persisted review text is the durable evidence, consistent with the AGENTS.md rule that journals are pruned and the persisted report is durable; this is not a new defect.

CURRENT-TREE / LATEST-JOURNAL EVIDENCE (new this sweep)
- Retained dev-loop journals (2026-11-28 through 2026-11-30) contain zero 'kind':'exe-build-queue' over-budget events. Every retained over-budget wait in that window is kind game-dll-build at stage game_build (e.g. logs/2026-11-30/20261130_030312/dev-loop/events.jsonl, logs/2026-11-29/20261129_213821, logs/2026-11-29/20261129_170954_01, logs/2026-11-28/20261128_235837). So this exact exe-build-queue signature has not recurred in retained logs; absence of a sample is unknown, not proof it stopped.
- The literal prior reason 'idle; waiting for a source change or explicit build/launch request' no longer exists in devscripts/dev-loop.py (rg: no match). Current reasons are built as: exe-build-queue reason = self.active_build_detail or self.last_message (dev-loop.py:3898); game-dll-build reason = self.game_build_detail or self.last_message (3915).
- EXE and game-DLL builds remain mutually exclusive in current code: start_build_worker returns immediately when self.game_build_worker is not None (dev-loop.py:4049-4050), and start_game_build_worker returns when self.build_worker is not None or active_build_generation is set (3168-3171). The prior starvation mechanism is still structurally possible, but a queued EXE wait would now carry last_message (the blocking build tail) instead of the literal 'idle'.

CONTRARY / ADJACENT EVIDENCE (same defect class, different kind)
- In current retained journals the game-dll-build over-budget reason is a raw truncated worker/compiler tail, e.g. 'SSA uncprop','raw':'tree SSA uncprop...' (logs/2026-11-30/20261130_030312) and '...39079.508,'build_attempt_id':'game-dll-...' (logs/2026-11-29/20261129_213821). This is the unreadable-reason defect the prior review flagged, migrated to game-dll-build. It is already tracked as issue-6e08d89b55e3 with fresh 2026-11-30 occurrences; it is not a new issue and is not fixed here.

ACCEPTANCE ASSESSMENT
- Wait field set, single issue, and single reviewer wake: satisfied by the record.
- 'build/run IDs': only partly met at creation. run_id is absent from the wait evidence itself (only related_run was filled later by the prior review via issue context), and the current wait dicts (dev-loop.py:3874-3906) still do not emit a run id.

INFERENCE / UNCERTAINTY
- Inference: the recorded starvation (queued EXE build behind an active game-DLL worker) is consistent with the mutual-exclusion code that still exists. Uncertainty: it cannot be re-verified against the pruned 2026-11-22 journal, and whether a queued EXE build now waits behind a game-DLL worker vs proceeding concurrently is unmeasured. I did not measure CPU/memory or object-cache contention for concurrent EXE+game-DLL builds.

NEXT DISCRIMINATING CHECK
- On the next real occurrence of a queued EXE build while a game-DLL worker is active, capture dev-loop events and compare (a) accepted request wall_time vs exe-build stage-setup wall_time (the starvation gap), (b) the exe-build-queue/game-dll-build wait reason string, and (c) whether the wait evidence carries a run_id. If the gap reappears with a raw JSON/compiler-tail reason or no run_id, the diagnostic/identity defects persist; if no exe-build-queue event appears in a full session with mixed builds, record that the signature is dormant but unmeasured.

## Review (correction-active-recurrence-false-positive-generator)

### 2026-11-30T06:45:14.775Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Correction and addendum to review id 693 (issue-review-sweeper, read-only, 2026-11-30). Prior text is preserved; this fixes one over-claim.

CORRECTION
- My statement that retained dev-loop journals contain zero exe-build-queue over-budget events is true only for the files present under logs/. It must NOT be read as 'the signature is dormant.' The exe-build-queue class is actively recurring on 2026-11-30.
- issue-9a4503f6ed68 already records a fresh exe-build-queue occurrence: wait exe-build-queue:47794.731 (60.596s) fired 2026-11-30T06:06:42Z while a real game-DLL build (gen 931, game-dll-20261130T060159675728Z-0906dc, 347.44s, success) held the single build slot; it recurred as issue-24f240dae10e at 06:17:27Z behind gen 932, with older instances issue-f92715ba3c7f and this issue-4891874dd02b.
- I searched logs/ for 'exe-build-queue' and for the specific wait ids 47794.731 / 42402.296 and issue-31d2a5715e73: no matches, so the 2026-11-30 exe-build-queue journals are also not retained. The recurrence is established from durable issue records, not journals.

CORRECTED ROOT CAUSE
- This class is a false-positive generator, not an idle queue. check_wait_budget's exe-build-queue branch (dev-loop.py:3889-3906) does not consider game_build_worker or game_build_status, so it fires for every EXE build queued behind a >60s game-DLL build, while a genuine game-DLL stall is already covered by the game-dll-build branch (3907-3923). The EXE/game-DLL serialization is deliberate (start_build_worker returns while game_build_worker is not None, dev-loop.py:4049-4050).

NEXT DISCRIMINATING CHECK (supersedes the 'dormant' framing; rest of review id 693 stands)
- Confirm whether the exe-build-queue branch now skips recording while game_build_worker is active (or game_build_status=='building'). If it does not, the smallest fix is to skip or fold the exe-build-queue wait into the game-dll-build wait and record queue_started_utc plus the blocking build_attempt_id/generation as first-class fields. That both removes this false-positive source and reduces duplicate wait issues. No source, build, or run changed here.

## Agent suggestion

### 2026-12-03T22:00:23.617Z — build-wait-reviewer

New occurrence of the false-positive class documented in review 694, recorded at issue-845cbc5375de (review 775): wait exe-build-queue:16269.370, stage build_pending, elapsed 60.243s, opened 2026-12-03T21:32:11Z. It fired while game-DLL attempt game-dll-20261203T213047026620Z-6d0bb1 (build-request-6574bb61e546, rl-controls, gen 1004) held the slot from 21:30:47Z to ~21:35:10Z. The current tree still lacks a guard: check_wait_budget (devscripts/dev-loop.py:3889-3906) keys only on build_pending + pending_build_since_monotonic and does not consult game_build_worker/game_build_status, and start_build_worker still returns while game_build_worker is active (4049-4050). New variant detail: reason is the constructor idle default and request_ids is empty because _queue_build_if_needed (3074-3082) sets build_pending without a request id or truthful active_build_detail. This strengthens the review-694 fix (fold/skip exe-build-queue while a game-DLL build is active, carry queue_started_utc + blocking attempt + run_id). No code changed here; not claiming the fix.
