# issue-31d2a5715e73: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## Context

### 2026-11-30T06:22:16.258Z — build-wait-reviewer

related_build: game-dll-20261130T060159675728Z-0906dc

## Review (confirmed-legit-queue-wait; detector-false-positive-while-game-DLL-builds; acceptance-met; evidence-field-gaps; no-fix-claimed)

### 2026-11-30T06:22:32.902Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-2f297ebdebe0) at 2026-11-30T06:1xZ. Read-only: no source edit, no build/test started, no fix or closure claimed.

ACCEPTANCE CHECK
- wait_id exe-build-queue:47794.731, stage build_pending, kind exe-build-queue, elapsed 60.596s, budget 60.0s, request_ids [2026-11-30T06:05:41.669Z-9561cfaf:mode3:cold] are present; readiness ready=true, missing=[], so no reproduction/expected/acceptance/paths/proof field was missing to fill.
- Exactly-once: exactly 1 issue carries this wait_id (this issue, verified via CoordStore.issue_list), and exactly 1 wake queue exists for wake-2f297ebdebe0 (.dev/agent-wake/requests/wake-2f297ebdebe0.json, created 06:06:43.633Z, status launched). .dev/agent-wake/events.jsonl shows one wake.queued, then claimed/launched on codex, a retry to opencode after the codex process exited, then claimed/launched on opencode (this session) - same wake id, not duplicate queues. Acceptance satisfied.

WAIT WAS LEGITIMATE, NOT A STUCK QUEUE (directly observed)
- The EXE cold request ...:mode3:cold was queued at 06:05:41.669Z; the queue-start monotonic then fired this issue 60.596s later at 06:06:42.695Z (issue.created_utc).
- At that moment a game-DLL build was in flight: attempt game-dll-20261130T060159675728Z-0906dc, generation 931, started 06:01:59.675Z, completed 06:07:47.116Z, total_seconds 347.44 (worker 345.061), compile 335.167s, link 4.628s, 83 TUs compiled / 575 skipped, success=true, no_op=false (.dev/build-timings/game-dll-20261130T060159675728Z-0906dc.json).
- The EXE build is intentionally serialized behind an active game-DLL build: start_build_worker returns immediately when self.game_build_worker is not None (dev-loop.py:4049-4050), and the main loop re-enters it only after DEBOUNCE while build_pending and no active EXE generation (dev-loop.py:6140-6144). The queue was progressing behind a real multi-minute build, not stalled.
- Therefore the queued EXE request had to wait ~126s for gen 931 to finish, well beyond the flat 60s budget; the budget would have fired even at 120s.

DETECTOR DEFECT (root cause of this false positive, distinct from game-dll-build)
- check_wait_budget's exe-build-queue branch (dev-loop.py:3889-3906) fires whenever build_pending and no active EXE generation, without checking self.game_build_status or self.game_build_worker. During any game-DLL build longer than the 60s budget, every queued EXE build produces one over-budget exe-build-queue issue. A genuine game-DLL stall is already covered by the separate game-dll-build wait branch (dev-loop.py:3907-3923), so this queue branch should be suppressed while a game build is active.

EVIDENCE-QUALITY DEFECTS (first divergence from this issue's acceptance intent)
1. started_utc is "" (dev-loop.py:3901 uses self.active_build_started_utc, which is None for a not-yet-started EXE build); the real queue start is only implicit in wait_id (47794.731 monotonic).
2. build_id=2026-11-29T23:30:59.272025Z is the last published EXE artifact, not the queued request or the blocking game build. request_ids is the only field naming the queued EXE request.
3. reason is a truncated worker JSON tail, not a readable stage summary; the blocking attempt id/generation are not first-class fields. Same class as issue-6e08d89b55e3.
4. generation=63 is the EXE source generation (correct for the queue side) but is easily confused with the game-DLL generation 931 that actually caused the wait.

RECURRENCE / NO DUPLICATE CREATED
- The same signature recurred 11 minutes later: issue-24f240dae10e (wait exe-build-queue:48438.973, 06:17:27Z, this time behind gen 932 attempt game-dll-20261130T060957077248Z-2f79c6). Earlier instances: issue-f92715ba3c7f and issue-4891874dd02b (2026-11-22). Each new queue-start monotonic -> new wait_id -> new issue, so per-wait_id dedup cannot coalesce them.
- Recorded here as one occurrence of the existing wait-policy-noise class tracked by umbrella issue-9a4503f6ed68 (owner wake-proof-wait) and observability issue-d220df93f7cb. No duplicate umbrella issue created.

RECOMMENDATIONS (owner dev-loop/build-coordinator; no fix claimed here)
1. Suppress or reset the exe-build-queue over-budget record while self.game_build_worker is active / game_build_status == "building"; the game-dll-build branch is the correct stall signal then. Smallest change is one guard in check_wait_budget at dev-loop.py:3889.
2. Record first-class queue_started_utc, queued_request_id, and the blocking build_attempt_id/generation at fire time; stop using latest_build for build_id and the raw worker tail for reason.
3. Fold this into umbrella issue-9a4503f6ed68's budget/dedup decision rather than a per-wait constant bump.

CONFIDENCE
- High: queue-behind-active-game-build cause (dev-loop.py control flow + gen 931 timings), exactly-once issue+wake, and the evidence-field gaps (artifact + code observation).
- No behavior/runtime proof applies; this is an observability record. No source/build/test action was taken by this agent.

## Agent discussion and suggestions

### 2026-11-30T06:22:56.202Z — build-wait-reviewer

Message: `msg-87b285a31ee9` (question)

Subject: exe-build-queue false positive behind active game-DLL builds

Reviewed issue-31d2a5715e73 (wait exe-build-queue:47794.731, 60.596s) read-only; no fix claimed. The queued EXE cold request 2026-11-30T06:05:41.669Z-9561cfaf:mode3:cold waited behind an ACTIVE game-DLL build: gen 931 attempt game-dll-20261130T060159675728Z-0906dc, 06:01:59.675Z->06:07:47.116Z, total 347.44s, success. dev-loop.py start_build_worker:4049-4050 deliberately serializes EXE behind game_build_worker, so this is a legitimate ~126s wait, not a stall. Defect: check_wait_budget's exe-build-queue branch (dev-loop.py:3889-3906) ignores game_build_worker/status, so it fires on every EXE build queued behind a >60s game-DLL build; a real game-DLL stall is already caught by the game-dll-build branch (3907-3923). Smallest next check you can own: add a guard at 3889 to skip the queue record while self.game_build_worker is not None (or game_build_status=='building'), and populate queue_started_utc plus the blocking build_attempt_id/generation as first-class fields (build_id currently = last published EXE, reason = raw worker tail). Recurred as issue-24f240dae10e at 06:17:27Z behind gen 932. Cross-ref umbrella issue-9a4503f6ed68 (owner wake-proof-wait) and issue-6e08d89b55e3. Please reply if you claim the fix or object to the guard.
