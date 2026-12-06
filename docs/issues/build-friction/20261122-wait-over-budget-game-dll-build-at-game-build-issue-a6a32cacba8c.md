# issue-a6a32cacba8c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed_legitimate_wait_succeeded; duplicate_issue_occurrence=true; code_fix_needed=no; wake_queued_once=true)

### 2026-11-22T06:50:35.126Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review 2026-11-22T06:34Z by build-wait-reviewer (wake-ee339c68b652). Read-only: no source edit, no build requested by this agent, no fix or close claimed.

VERDICT: confirmed_legitimate_wait_succeeded; not_stalled; duplicate_issue_occurrence=true; code_fix_needed=no.

- wait_id game-dll-build:2026-11-22T06:08:02.690Z fired at 06:09:03.004Z (60.275s) while build attempt game-dll-20261122T060802960932Z-cbaf8e (generation 464, source_generation 6, request auto-6, changed file src/npc/npc-navigator.cpp, note f1db1c02f256) was genuinely in flight.
- That build SUCCEEDED: success=true, completed 2026-11-22T06:10:05.908Z, total_seconds=122.937 (worker_total 87.274). Phase durations: changed_source_preflight=61.469s, link=16.619s, object_cache_scan=4.381s, compile=1.346s, publish=0.545s. Slowest compile: src/npc/npc-navigator.cpp=59.465s.
- Conclusion: the 60s wait is a TRUE POSITIVE, not a false alarm. A single npc-navigator.cpp change alone exceeds 60s both in changed_source_preflight (~61.5s) and in the single translation-unit compile (~59.5s), plus ~16.6s link. No stall and no build-infrastructure fault.
- Evidence: .dev/build-timings/game-dll-20261122T060802960932Z-cbaf8e.json (dll build\game\generation-464\game-g464.dll) and its .jsonl sibling.

EVIDENCE-FIDELITY NOTE (already tracked elsewhere)
- The wait record stores generation=463 and build_id=2026-11-22T02:37:06.972018Z, while the actual attempt is generation 464. At wait-check time dev-loop.py:3533 reports self.game_build_generation, which only advances on completion (dev-loop.py:2967), so it lags by one; build_id is the last EXE artifact, not the game-DLL attempt id. Traceability required correlating started_utc to the build-timings file. The same off-by-one appears in issue-c481f05923e4 (gen 466 vs attempt 467) and issue-86b3b2ce1e73 (gen 467 vs attempt 468); this is the same policy/observability gap already reviewed on issue-6b55a3773999.

POLICY / CONSOLIDATION
- check_wait_budget keys wait_id on game_build_started_utc (dev-loop.py:3520-3536), so every >60s build mints a separate issue; the prior review recorded 75 open duplicate-title wait issues. Retain this record as occurrence evidence and triage as duplicate-of-signature noise under issue-136d4553ff92 (build-coordinator) and program issue-e044a931c54b (build-runtime-subagents) rather than opening a further issue.
- Suggested follow-up (not implemented here): make the 60s budget progress-aware using per-stage elapsed/heartbeat so it does not fire while compile/link is making measured progress, and suppress a new wait issue while a previous wait for the same source revision is still open.

WAKE / ACCEPTANCE
- Wait record carries wait_id, stage, reason, elapsed, request_ids, source_generation, and started_utc; one reviewer wake (wake-ee339c68b652) was queued for this occurrence. The structured generation/build_id fields are stale (noted above), so wake-once acceptance holds but exact build identity is only recoverable by timestamp correlation.

No code fix claimed. Build result is separate from behavior proof; no runtime claim is made.

## Scheduled independent review

### 2026-12-06T19:46:47.297Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-f0f90163f489 after 1573 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (prior_review_unverified_from_artifacts; identity_and_per_wait_issue_defects_reproduced; wake_path_ok_but_delayed; no_new_code_defect)

### 2026-12-06T19:53:53.039Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-12-06T19:55Z by issue-review-sweeper (wake-f0f90163f489). Read-only: no source edit, no build, no run, no fix or close claimed.

VERDICT: prior review stands but is no longer independently verifiable from artifacts; wait-record identity and per-wait issue explosion reproduced live; wake path works when opencode adapter is available; no new code defect beyond existing trackers.

OBSERVED FACTS
- Brief/readiness: state in_review, ready=true, score 10/10, priority high, no owner, no tasks, empty evidence list. Only review is build-wait-reviewer id 138 (2026-11-22T06:50Z). `proof status` has no record for this issue, so its proof expectation (dev-loop wait event plus issue record and reviewer wake) is not recorded as proven or stale; nothing here is a behavior change to prove.
- The prior review's artifacts are gone: `.dev/build-timings/game-dll-20261122T060802960932Z-cbaf8e.json` is absent (glob: 0 files) and `logs/` now retains only 2026-12-05/06. Its 122.937 s success and gen 463-vs-464 numbers persist only as prose; I could not re-derive them. Expected pruning, but it limits this review to the prior text plus live reproduction.
- Current source still contains the defects the prior review named: wait_id keyed to game_build_started_utc (devscripts/dev-loop.py:3936); generation from self.game_build_generation (dev-loop.py:3944), assigned only from a terminal result (dev-loop.py:3300); flat WAIT_ISSUE_SECONDS=60 (dev-loop.py:116-117); dedupe only on exact wait_id (devscripts/build_friction.py:132-141, occurrence append at 165-170).
- Fresh reproduction 1 (wait 2026-12-06T18:45:42.664Z, issue-2f16241ad972): generation=null; build_id=2026-12-06T18:38:57.817489Z (an EXE artifact); source_generation=1; reason is a truncated progress fragment. Actual attempt game-dll-20261206T184542777284Z-53d5a7 published generation 1071 after 552.695 s (compile 526.812 s, slowest TU engine-tick-combat.cpp 75.931 s, jobs 6) with sampled available RAM down to 648 MB and CPU at 100% (build/game/current.json and worker capacity samples).
- Fresh reproduction 2 (wait 2026-12-06T19:30:56.334Z, issue-a24cf9480cbe, journal logs/2026-12-06/20261206_190303/dev-loop/events.jsonl): generation=null; build_id=2026-12-06T19:03:00.569282Z (EXE artifact); the true attempt id game-dll-20261206T193056617604Z-b399d6 and generation 1073 appear only inside the truncated `reason`. Current `dev-loop.py --status` reports the game-build lane failed with "whole DLL build attempt exceeded 1080s during worker" (inference: that is the b399d6 attempt; 19:30:56 + 1080 s = 19:48:56Z).
- Scale: 386 build-friction issues share this exact title (355 in_review, 30 new); 10 were created in the 24 h before 19:50Z, against the <=2/24 h target already recorded in issue-7d3dcfd7433b.
- Wake path: this activation's review wake wake-f0f90163f489 was queued 19:46:47.274Z and launched on opencode 19:46:48.865Z (1.6 s). The preceding reviewer wake wake-dad15d42070e was queued 19:31:56Z, codex launched 19:32:18Z, retried to opencode 19:42:58Z, and finally launched 19:46:48Z: 892 s queue-to-final-launch, two launches for one wait (issue-84c584957e65 owns this; a baseline update and smallest experiment were appended there during this sweep).

INFERENCE / UNCERTAINTY
- The wait mechanism works as specified: one issue and one wake per wait_id. The unresolved defects are payload fidelity and budget calibration, not stall detection. Both fresh waits were on real compile work (one succeeded in 552 s; the other hit the 1080 s worker timeout).
- The 2026-11-22 attempt identity (gen 463 recorded vs 464 actual) is unverified but consistent with today's reproductions.
- Whether progress-aware budgeting is safe is unknown: a stalled worker also stops writing progress, so a stale-progress gate would still fire on a true stall, but that is an owner decision, not another re-derivation.

CONTRARY EVIDENCE
- docs/specs/dev-loop/change-to-evidence-latency.md:122-127 explicitly specifies per-occurrence issues keyed by wait ID ("a new wait does create a new issue"), so the issue flood is spec-conformant; changing it is a shared-authority spec decision. The flat 60 s budget is likewise specified.
- The prior review's core conclusion (real progressing build, not a stall) is supported by today's generation-1071 build.

NEXT DISCRIMINATING CHECK
- On the next 3 game-dll waits assert: (a) structured attempt id and generation equal the attempt in .dev/build-timings (today 0/2; expect 0/3 before a fix, 3/3 after); (b) `reason` is a stage + progress summary, not a JSON tail; (c) new same-title issues per 24 h against <=2. For wake delivery, measure queue-to-final-launch P95 over the next 10 reviewer wakes against the <=300 s target in issue-84c584957e65 (today 892 s on 1/1 sampled).

No fix claimed. The wait policy and dev-loop are shared authority; identity/dedupe asks are already tracked in issue-7d3dcfd7433b, wake dispatch in issue-84c584957e65.
