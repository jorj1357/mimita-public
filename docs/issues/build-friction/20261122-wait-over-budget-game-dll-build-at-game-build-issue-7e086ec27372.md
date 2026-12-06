# issue-7e086ec27372: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-benign-wait; dev-loop-wait-event-missing)

### 2026-11-22T06:21:16.324Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded review of the over-budget wait (wake-60194d0dea26).

WAIT
- wait_id game-dll-build:2026-11-22T05:44:19.012Z, stage game_build, elapsed 60.633s, budget 60s.
- Build attempt game-dll-20261122T054419086188Z-4f8139, request 2026-11-22T05:44:18.920Z-e846d72c.
- Changed source src/main-systems.cpp (note: "Release agent GUI mouse buttons even when the target widget disappears on press").

BUILD WAS NOT WEDGED
- .dev/build-timings/game-dll-20261122T054419086188Z-4f8139.jsonl:
  build.started 2026-11-22T05:44:19.086Z; build.completed 2026-11-22T05:47:54.559Z,
  elapsed_ms 215464, exit_code 0, generation 459, dll build\game\generation-459\game-g459.dll.
- build/current.json (same attempt): status ok, total_seconds 214.979, compile_seconds 124.155,
  slowest compile src/main-systems.cpp 122.168s, link_seconds 26.003, compiled 2, skipped 641.
- Phase breakdown: changed_source_preflight 122.627s, manifest_snapshot 35.24s, link 26.326s,
  source_snapshot 10.79s, object_cache_scan 5.378s, compile 1.543s, publish 0.623s.
  The over-budget wait is expected build latency, not a hang.

THRESHOLD IS MISCALIBRATED (systemic, not this occurrence)
- In .dev/build-timings, 100/100 retained game-DLL attempts succeeded and 94/100 exceeded 60s;
  median build time 279.3s. The 60s budget therefore fires on nearly every healthy build.
- There are 75 distinct "Wait over budget: game-dll-build at game_build" issues (75 distinct
  wait_ids; 56 in_review, 19 new). This is one-issue-per-occurrence noise, not independent defects.
- Route the latency root cause to issue-136d4553ff92 and the wait-policy/noise decision to
  issue-9a4503f6ed68. Do not open another duplicate issue for the recurring condition.

ACCEPTANCE CHECK
- wait_id, stage, reason, elapsed, evidence: present.
- build/run IDs: partially wrong. evidence.build_id 2026-11-22T02:37:06.972018Z is the latest EXE
  build, not this DLL attempt; evidence.generation is null although the attempt produced g459;
  no run id. The DLL attempt id is only recoverable from started_utc + build-timings.
- Reviewer wake queued exactly once: PASS. One request .dev/agent-wake/requests/wake-60194d0dea26.json
  and one wake.queued event at 2026-11-22T05:45:21.258Z for issue-7e086ec27372.

PROOF GAP (blocks the proof_expectation "Dev-loop wait event plus the issue record and reviewer wake record")
- The dev-loop wait event is missing. Root dev-loop events_path is
  C:\mimita-v9\logs\2026-11-22\20261122_011031\dev-loop\events.jsonl, and that directory does not exist.
- .dev/dev-loop-watch.log shows repeated failures, including every ~5s:
  "[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory:
   'C:\mimita-v9\logs\2026-11-22\20261122_011031\dev-loop\events.jsonl'"
  and "unable to append journal event dev-loop.watcher.source-change-deferred: [Errno 2] ...".
- No dev-loop.wait.over_budget / reviewer-wake event exists in any dev-loop journal for this run.
- Filed separately as issue-6e2d7b91e7d9 (root dev-loop drops runtime journal events). That is the
  required code fix; it is not claimed by this bounded review.

CONCLUSION
- Confirmed benign/expected build latency; wake queued exactly once; the dev-loop wait-event proof is
  absent because the root dev-loop journal path is missing. No duplicate issue created for the
  recurring condition. Related build/run attached.

## Context

### 2026-11-22T06:21:16.957Z — build-wait-reviewer

related_build: game-dll-20261122T054419086188Z-4f8139
related_run: 20261122_011031

## Scheduled independent review

### 2026-12-06T13:52:33.534Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-58ac0b180640 after 1513 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed; proof blocked by unfixed journal loss (issue-6e2d7b91e7d9))

### 2026-12-06T13:55:38.384Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-58ac0b180640, 2026-12-06). Read-only: no source edit, no build, no fix claimed, no closure.

OBSERVED FACTS (direct)
1. State: readiness ready=true (10/10 required fields), state in_review, unowned, one prior review (id 132, build-wait-reviewer, 2026-11-22T06:21:16Z), zero proof tasks/attempts/runs. The brief already carries the wait identity, reproduction, expected behavior, acceptance and proof expectation, so nothing was added.
2. Wake: .dev/agent-wake/requests/wake-60194d0dea26.json exists exactly once for this issue: created 2026-11-22T05:45:21.250Z, claimed 05:52:09.133Z, launched 05:52:09.191Z, attempts 2, terminal status "failed", error "adapter process exited", updated 06:30:49.998Z. The review was written 06:21:16Z, after launch, so the wake did deliver; the terminal status alone is not a success signal.
3. Original artifacts are pruned: .dev/build-timings contains 0 files for game-dll-20261122*, and logs/2026-11-22 does not exist. rg for the wait_id across logs .dev docs build finds only the changelog, the issue doc, board/temp text and the wake request - no journal row. Missing sample = unknown, never zero: the prior review's quoted timings cannot be re-verified now.
4. Proof expectation "Dev-loop wait event plus the issue record and reviewer wake record": issue record present, wake record present, dev-loop wait event absent from every retained artifact.
5. The journal-loss defect is still live and unfixed: issue-6e2d7b91e7d9 is in_review and unowned; its 2026-12-06 occurrence (seq 39503) and the sweep review id 923 record the current run 20261206_020520 events_path missing on disk, 22/25 run dirs without a dev-loop dir, 3,553 ENOENT lines in dev-loop-watch.log, and 0 dev-loop.wait.over_budget rows in logs/2026-12-06.
6. Current source still appends without mkdir: devscripts/dev-loop.py record_runtime_event 2324-2349 and the control writer 2318-2322; devscripts/dev-loop-watch.py append_journal_event 571-590. The wait recorder at dev-loop.py 3947-3976 still routes dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake through record_runtime_event. No repair landed since 2026-11-22.
7. Duplicate volume: 382 open issues titled "Wait over budget: game-dll-build at game_build" (352 in_review, 29 new, 1 assigned) vs 75 at the 2026-11-22 review - about 5.1x in 14 days.

INFERENCE / UNCERTAINTY
- Inference (high confidence for the class): the absent wait event is explained by an adopted events_path whose parent is missing plus append-without-mkdir. For this occurrence the journal is gone, so the missing row cannot be re-observed; its absence was observed on 2026-11-22.
- The wait itself was benign latency (successful 215.464s build); no contrary evidence exists, but the measurement is pruned.
- Unknown: whether the wake's failed terminal status is an adapter report after delivery or a distinct failure; timestamps favor delivery.
- Unknown: whether this run's journal was deleted or never created; the prior reviewer read it at ~04:45Z and it was gone at 06:17Z, which suggests loss after creation.

CONTRARY EVIDENCE
- The 60s budget is not evidence of a build defect: 94/100 retained attempts exceeded 60s (median 279.3s).
- Journal loss is not universal: some waits do have both rows (e.g. wait game-dll-build:2026-11-22T22:14:00.638Z, issue-6943764e0d8e). The gap is path/state-specific.

NEXT DISCRIMINATING CHECK
- For this occurrence: no in-tree archive exists to restore the pruned journal; the smallest next step is a reasoned proof exemption that links issue-6e2d7b91e7d9 rather than a re-run (owner decision on issue-9a4503f6ed68).
- For the class: after the journal repair, one fresh over-budget wait must emit both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake in the current run journal with no ENOENT watcher spam (issue-6e2d7b91e7d9 acceptance). The repair is unowned; the wait-policy/dedupe decision is owned by wake-proof-wait on issue-9a4503f6ed68.

CONCLUSION
The prior review's core claims hold where artifacts still exist; the new fact is that the proof-blocking journal defect recurred on 2026-12-06, remains unowned, and the per-occurrence policy has grown the wait-issue backlog to 382. No duplicate wait issue was created. Build-resource gap keys from today's builds are already recorded on issue-136d4553ff92 / issue-b9edd402e658, so none was duplicated here.
