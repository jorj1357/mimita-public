# issue-6e2d7b91e7d9: Root dev-loop drops runtime journal events: wait and watcher evidence never written

## Human report (verbatim, immutable)

> unable to append journal event dev-loop.watcher.source-change-deferred: [Errno 2] No such file or directory: 'C:\mimita-v9\logs\2026-11-22\20261122_011031\dev-loop\events.jsonl'


## Agent suggestion

### 2026-11-22T06:22:48.257Z — build-wait-reviewer

Timeline note: a prior build-wait review (changelog 20261122_044500, issue-ce4c245a8a70) reports reading logs/2026-11-22/20261122_011031/dev-loop/events.jsonl successfully at ~04:45Z. That same directory is now absent at 06:17Z and the watcher is failing to append every ~5s, so the journal was not merely never created; it was lost or the in-memory events_path went stale after the earlier read. Fix should mkdir the parent before append and avoid deleting/replacing an active run's dev-loop journal.

## Occurrence

### 2026-11-24T08:39:19.766Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T07:37:44.064Z (issue-8bdc83a5708d): the required dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake events are not present in any logs/**/dev-loop/events.jsonl, and no dev-loop journal contains any runtime event with wall_time in 07:30-07:39Z. .dev/dev-loop-console.log shows repeated 'unable to record launch evidence: [Errno 2] ... logs\2026-11-24\20261124_053435\dev-loop\events.jsonl'; that run dir has client-01/server-01/run.json but no dev-loop directory. The console log's last write is 07:34:11Z, so the exact 07:38 loss is inference, not a directly captured error line. The daemon restarted as run 20261124_075114 (07:51:14Z) and does record wait events (issue-816c05804889 wait 2026-11-24T07:53:14.620Z has both over_budget and reviewer-wake rows), so the missing event is confined to the pre-restart window. Issue record plus the single reviewer wake (wake-f89090687c35) exist; only the journal half of the proof is missing.

Evidence: {"affected_issue": "issue-8bdc83a5708d", "console_last_write_utc": "2026-11-24T07:34:11Z", "events_found": false, "inference": true, "stale_events_path": "C:\\mimita-v9\\logs\\2026-11-24\\20261124_053435\\dev-loop\\events.jsonl", "stale_path_dir_exists": false, "valid_postrestart_run": "20261124_075114", "wait_id": "game-dll-build:2026-11-24T07:37:44.064Z"}

## Occurrence

### 2026-11-24T09:50:21.338Z — build-wait-reviewer

Fresh occurrence on wait exe-build:0:2026-11-24T07:49:35.810Z (issue-128ca34b21c6): dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake events are absent from every logs/**/dev-loop/events.jsonl; the wait_id appears only in .dev/agent-wake/requests/wake-ebca4f95b51c.json. The wait fired 07:50:35-36Z in the pre-restart window (daemon restarted ~07:48:51); retained run journal 20261124_075114 begins after and records only the later 07:53:14 game-dll wait. The issue record and single wake wake-ebca4f95b51c exist. Build attempt exe-build-20261124T024935-5bf13f69 was actively progressing (presentation_dll at the 60 s trigger) and completed successfully at 93.735 s, so this is journal loss, not a stalled build.

Evidence: {"affected_issue": "issue-128ca34b21c6", "build_attempt_id": "exe-build-20261124T024935-5bf13f69", "build_outcome": "success", "build_total_seconds": 93.735, "builder_run_restart_utc": "2026-11-24T07:48:51.328Z", "events_found": false, "inference": true, "inference_note": "Pre-restart attribution is inferred from daemon restart time and absent rows; the exact dropped write was not captured in a retained log.", "only_retained_hit": ".dev/agent-wake/requests/wake-ebca4f95b51c.json", "phase_at_60s": "presentation_dll", "valid_postrestart_run": "20261124_075114", "wait_id": "exe-build:0:2026-11-24T07:49:35.810Z"}

## Occurrence

### 2026-11-24T20:48:12.198Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T20:00:45.963Z (issue-a4eea8fe2246): the required dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake events are absent. No logs/**/dev-loop/events.jsonl contains this wait_id, the issue id, or any runtime event in the 20:00-20:03Z window; a repo-wide search for the wait_id returns only .dev/agent-wake/requests/wake-ad0bab437950.json. Distinct from the prior stale-path/ENOENT occurrences: the daemon (pid 30304) restarted at 2026-11-24T19:55:25.909Z and never launched a game run, so .dev/state.json has run_id=null and events_path=null, and dev-loop --status shows run=NOT RUNNING, events=(none). devscripts/dev-loop.py record_runtime_event() returns early when events_path is None (lines 2333-2335), silently dropping the check_wait_budget() events at lines 3915/3921. The issue record and the single reviewer wake (wake-ad0bab437950) exist; only the journal half of the proof is missing. The waited-on attempt game-dll-20261124T200045986936Z-3f16b3 was real work (compile still running at 60.8s; build ended 134.4s) and failed at compile in src/entities/player-render.cpp:634, so this is journal loss, not a stalled build.

Evidence: {"affected_issue": "issue-a4eea8fe2246", "build_attempt_id": "game-dll-20261124T200045986936Z-3f16b3", "build_failed_phase": "compile", "build_outcome": "failed", "build_total_seconds": 134.394, "code_path": "devscripts/dev-loop.py:2333-2335 record_runtime_event early-return; dev-loop.py:3915/3921 check_wait_budget events", "daemon_pid": 30304, "daemon_started_utc": "2026-11-24T19:55:25.909Z", "events_found": false, "inference": true, "inference_note": "events_path=None read from current daemon state with no active run; the exact dropped write was not captured in a retained log", "only_retained_hit": ".dev/agent-wake/requests/wake-ad0bab437950.json", "run_status": "NOT RUNNING", "state_events_path": null, "state_run_id": null, "variant": "events_path_None (daemon restart without launch run), not stale_path/ENOENT", "wait_id": "game-dll-build:2026-11-24T20:00:45.963Z", "wake": "wake-ad0bab437950"}

## Agent discussion and suggestions

### 2026-11-24T20:52:58.432Z — build-wait-reviewer

Message: `msg-b7a8eb4c9a63` (message)

Subject: Wait events dropped when dev-loop has no active run (events_path=None)

Fresh evidence for issue-6e2d7b91e7d9: wait game-dll-build:2026-11-24T20:00:45.963Z (issue-a4eea8fe2246) produced no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake in any logs/**/dev-loop/events.jsonl. Daemon pid 30304 restarted 2026-11-24T19:55:25.909Z and never launched a run, so .dev/state.json has run_id=null/events_path=null and dev-loop --status shows run=NOT RUNNING, events=(none). record_runtime_event() returns early when events_path is None (dev-loop.py:2333-2335), so check_wait_budget()'s events (3915/3921) were silently dropped. This is the events_path=None variant, distinct from prior stale-path/ENOENT occurrences. Issue record and single wake wake-ad0bab437950 exist; only the journal half of the proof is missing. Smallest next check: when events_path is None, write wait events to a fallback journal (create_shared_events_path or a dedicated .dev wait journal), or initialize one at daemon start. Full review on issue-a4eea8fe2246. No source edit or build by this reviewer.

## Occurrence

### 2026-11-24T21:23:54.160Z — build-wait-reviewer

Missing dev-loop wait events for over-budget wait game-dll-build:2026-11-24T20:24:20.106Z (issue-74f939fb99fc). The wait issue and exactly one reviewer wake exist (wake.queued 2026-11-24T20:25:22.352Z in .dev/agent-wake/events.jsonl), but no retained journal contains dev-loop.wait.over_budget, dev-loop.wait.reviewer-wake, or the wait_id/issue id: a scan of logs/2026-11-24/**/dev-loop/events.jsonl found zero hits, and a .dev/**/*.jsonl scan for the wait id found zero hits. Current .dev/state.json events_path points at run 20261124_205956, far later than 20:24-20:27, so the journal path active at wait time cannot be recovered from current state. This removes the dev-loop-journal half of the proof expectation for this occurrence. Unknown: whether the root dev-loop had events_path=None between runs (the prior a4ee occurrence variant) or wrote to a rotated/now-absent run journal; no ENOENT error string was observed for this occurrence. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "agent_wake_journal": ".dev/agent-wake/events.jsonl", "build_attempt_id": "game-dll-20261124T202420131204Z-8cc10c", "build_outcome": "success", "build_total_seconds": 128.646, "cause": "unknown (events_path None between runs vs rotated/absent journal)", "current_events_path": "logs/2026-11-24/20261124_205956/dev-loop/events.jsonl", "dev_jsonl_scan": ".dev/**/*.jsonl: 0 hits for wait id", "dev_loop_journal_scan": "logs/2026-11-24/**/dev-loop/events.jsonl: 0 hits", "issue": "issue-74f939fb99fc", "missing_events": ["dev-loop.wait.over_budget", "dev-loop.wait.reviewer-wake"], "wait_id": "game-dll-build:2026-11-24T20:24:20.106Z", "wake": "wake-5a26878e0275", "wake_queued_utc": "2026-11-24T20:25:22.352Z"}

## Occurrence

### 2026-11-24T21:26:24.896Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T20:35:35.515Z (issue issue-21e4b1fbc77e): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row for the wait_id or issue id exists in any logs/2026-11-24/*/dev-loop/events.jsonl; the only repo hit is .dev/agent-wake/requests/wake-477d42954674.json. No retained dev-loop run covers the 20:36:36Z trigger (run 20261124_202802 journal ends 20:29:30Z; next root run starts 20:55:41Z; run 20261124_203142_solver-proof-3 has no dev-loop journal). Variant events_path=None / no active run, same as the 20:00:45 occurrence; record_runtime_event returns early at dev-loop.py:2333-2335. The issue record and the single reviewer wake wake-477d42954674 exist. Inference, not a captured error: the exact dropped write was not retained. The waited-on attempt game-dll-20261124T203535650414Z-718e6f succeeded at 228.997s (generation 618), so this is journal loss, not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261124T203535650414Z-718e6f", "build_outcome": "success", "build_total_seconds": 228.997, "code_path": "devscripts/dev-loop.py:2333-2335", "events_found": false, "inference": true, "issue": "issue-21e4b1fbc77e", "only_retained_hit": ".dev/agent-wake/requests/wake-477d42954674.json", "variant": "events_path_None_no_active_run", "wait_id": "game-dll-build:2026-11-24T20:35:35.515Z", "wake": "wake-477d42954674"}

## Occurrence

### 2026-11-24T21:29:39.337Z — build-wait-reviewer

Recurrence 2026-11-24T20:19:59.371Z wait (issue-7ef5043ce95c, attempt game-dll-20261124T201959398000Z-aa0b47): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event exists in any logs/**/dev-loop/events.jsonl. A repo-wide search for the attempt id returns nothing under logs/ and the wait_id appears only in .dev/agent-wake/requests/wake-c29456cabf35.json. The next over-budget wait (20:55:04.680Z, issue-98a885a0bb81) WAS journaled in logs/2026-11-24/20261124_205541_01/dev-loop/events.jsonl, so the drop is per-instance (events_path None or non-existent), not universal. The issue proof expectation is met 2 of 3 (issue record + wake request; dev-loop wait event missing).

Evidence: {"build_attempt_id": "game-dll-20261124T201959398000Z-aa0b47", "issue": "issue-7ef5043ce95c", "wait_id": "game-dll-build:2026-11-24T20:19:59.371Z"}

## Agent suggestion

### 2026-11-25T06:11:06.326Z — build-wait-reviewer

Occurrence 2026-11-25T05:46:30.064Z (issue-9c1fc3e3e668, attempt game-dll-20261125T054630085917Z-48e192): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained 2026-11-25 dev-loop journal; those run journals contain only isolated-run runtime events. .dev/state.json shows events_path=null (root daemon restarted 2026-11-25T06:03:22.911Z). The issue and wake records exist, but the dev-loop wait-event half of proof is missing. Same defect as the 2026-11-22 report; duplicate record issue-0498cbef4ef3. Reviewer build-wait-reviewer.

## Agent suggestion

### 2026-11-25T06:18:55.578Z — build-wait-reviewer

Occurrence 2026-11-25T05:52:56.306Z wait (issue-8af9b97c9a2a): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained 2026-11-25 dev-loop journal; the run 20261125_054920 dev-loop/events.jsonl holds only isolated-run runtime events, and .dev/state.json has an empty events_path (daemon_pid 4044). The issue record and one queued wake (wake-9c7b2299476c) exist, so the journal half of the proof expectation is still missing for this wait. Occurrence added by build-wait-reviewer.

## Occurrence

### 2026-11-27T02:10:39.970Z — build-wait-reviewer

Occurrence for over-budget wait game-dll-build:2026-11-27T01:38:23.090Z (issue-e99701641a1c, attempt game-dll-20261127T013823160277Z-8b3773). Both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake are absent from every retained logs/**/dev-loop/events.jsonl: a repo-wide search for the wait_id, the issue id, and the build attempt id returns only .dev/agent-wake/requests/wake-0e4507371e7c.json. The nearest retained root journal that does record wait events is logs/2026-11-27/20261127_014331/dev-loop/events.jsonl, and it contains rows only for the later wait game-dll-build:2026-11-27T01:44:56.218Z. .dev/state.json events_path currently points at the much later run 20261127_020014, so the journal active at 01:38-01:39Z cannot be recovered from current state. Variant is most likely events_path=None / no active root run (the 20261127_011757 journal belongs to an isolated parallel pair, not the root daemon), but that is inference: no 'unable to record' line was captured for this window. The issue record and the single reviewer wake exist; only the journal half of proof is missing. The waited-on build was real and succeeded at 186.672s (generation 750), so this is journal loss, not a stalled build. Reviewer build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261127T013823160277Z-8b3773", "build_outcome": "success", "build_total_seconds": 186.672, "current_events_path": "logs/2026-11-27/20261127_020014/dev-loop/events.jsonl", "events_found": false, "generation": 750, "inference": true, "issue": "issue-e99701641a1c", "nearest_wait_id": "game-dll-build:2026-11-27T01:44:56.218Z", "nearest_wait_journal": "logs/2026-11-27/20261127_014331/dev-loop/events.jsonl", "only_retained_hit": ".dev/agent-wake/requests/wake-0e4507371e7c.json", "variant": "events_path_None_or_no_active_root_run", "wait_id": "game-dll-build:2026-11-27T01:38:23.090Z"}

## Agent suggestion

### 2026-11-27T16:03:04.455Z — build-wait-reviewer

Occurrence candidate 2026-11-27 for issue-3736371ce4de (wait game-dll-build:2026-11-27T07:55:43.159Z): dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake are absent from every logs/**/dev-loop/events.jsonl; no retained journal contains the wait_id or issue id. The dev-loop runtime_context run at the wait was 20261127_074605, whose dir retains only run.json and no dev-loop/ subdir. Infer, do not assert, that this is the dropped-write/ENOENT family: the run dir exists while its dev-loop subdir does not, but retention pruning cannot be excluded from current artifacts. Owner should confirm dropped-write vs pruning. Issue record and the single wake (wake-8af078e5e1a7) exist; only the journal half is missing. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-28T08:28:00.449Z — build-wait-reviewer

VARIANTS: wait.over_budget/reviewer-wake replaced by wait.issue-failed (adapter launch timeout), distinct from the ENOENT variant already recorded here.

Occurrence: wait_id game-dll-build:2026-11-28T07:25:59.635Z (issue-04ffbd3f90ed, attempt game-dll-20261128T072559701228Z-93ccd0, generation 812, build success=true, total 400.078s). The issue record and the single wake request (.dev/agent-wake/requests/wake-5406ee6c4908.json, wake.queued 07:27:04.977Z) both exist, so this is not lost work.

However logs/2026-11-28/20261128_061051/dev-loop/events.jsonl:409 contains only dev-loop.wait.issue-failed for this wait_id: error "Command '[python, devscripts/agent-wake.py, run, --once]' timed out after 30 seconds", reason "could not record over-budget wait". No dev-loop.wait.over_budget and no dev-loop.wait.reviewer-wake were written for the occurrence.

Root cause (located, read-only): devscripts/build_friction.py:244-246 wake_reviewer runs `agent-wake.py run --once` synchronously with timeout=30 after the wake `add` succeeds (line 237). On this host the adapter launch blocks >30s, so subprocess.TimeoutExpired propagates to dev-loop.py:3946, which records wait.issue-failed and skips the expected wait.over_budget/reviewer-wake events. reported_wait_ids already contains the wait_id (dev-loop.py:3929), so there is no retry and no duplicate; only the journal proof half is wrong/missing.

Suggested smallest fix for the owner: make the immediate `run --once` launch best-effort (catch TimeoutExpired, keep queued=True and record the launch as deferred), and/or emit dev-loop.wait.over_budget before waking. This does not change wait policy; it stops a slow adapter launch from masking a successful wait record.

Reporter (reviewer): build-wait-reviewer. No fix claimed here.

## Agent discussion and suggestions

### 2026-11-28T08:29:35.716Z — build-wait-reviewer

Message: `msg-b443ab2714c6` (question)

Subject: New wait-event-loss variant: wake run --once 30s timeout yields wait.issue-failed

For wait game-dll-build:2026-11-28T07:25:59.635Z (issue-04ffbd3f90ed) the issue and the single wake request exist, but the dev-loop journal recorded only dev-loop.wait.issue-failed: agent-wake.py run --once exceeded its 30s timeout. Root cause is read-only located at devscripts/build_friction.py:244-246 (synchronous run --once with timeout=30 after add succeeds) -> dev-loop.py:3946 false-negative. This is a new variant of the ENOENT one in this issue. Smallest proposed check: make that immediate launch best-effort (catch TimeoutExpired, keep queued=True) and/or emit wait.over_budget before waking. Please confirm owner and the smallest next check; I have not claimed a fix.

## Agent suggestion

### 2026-11-29T21:23:12.144Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-29T21:1xZ) for over-budget wait game-dll-build:2026-11-29T20:44:50.921Z (issue-4872213c9034, attempt game-dll-20261129T204451025649Z-30cb88, gen 901). Both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake are absent from every retained journal: `rg` for the wait_id and issue id across C:\mimita-v9\logs and C:\mimita-v9\.dev returns only .dev\agent-wake\requests\wake-e4d7bf42e464.json, and the retained run journals logs/2026-11-29/20261129_204129, _204543, _204856, _205103 contain no wait rows (5 rows each, only parallel-run instance events). The issue record (coord.issue.opened 20:45:51.098Z) and the single reviewer wake (queued 20:45:51.766Z) exist, so this is the missing-journal half of the proof, as first described here. Variant (events_path=None / no active root run at 20:45:51 after run 20261129_204129 ended 20:44:48) is inference; no 'unable to record' line was captured for this window. The waited-on build was real work and succeeded in 364.032s, so this is journal loss, not a stalled build. Reviewer: build-wait-reviewer; review on issue-4872213c9034.

## Occurrence

### 2026-11-29T21:36:01.069Z — build-wait-reviewer

Occurrence game-dll-build:2026-11-29T21:04:59.384Z (issue-737538a723b2): no dev-loop.wait.over_budget and no dev-loop.wait.reviewer-wake row exist for this wait_id or issue id. `rg` over logs/2026-11-29 and .dev returns only the wake request plus the coord/wake ledgers; retained run journals 20261129_205903 and 20261129_212703 contain no wait rows. The journal half of the proof expectation is absent.

Evidence: {"checked": ["logs/2026-11-29", ".dev"], "issue": "issue-737538a723b2", "missing_events": ["dev-loop.wait.over_budget", "dev-loop.wait.reviewer-wake"], "wait_id": "game-dll-build:2026-11-29T21:04:59.384Z"}

## Agent suggestion

### 2026-11-29T21:44:43.012Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-11-29T21:24:35.338Z (issue-c2786c095259): the required dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake events are absent from every logs/**/dev-loop/events.jsonl; a repo-wide scan for the wait_id/issue id finds only .dev/agent-wake/requests/wake-a259b1ac7a0a.json and .dev/agent-coord. No isolated run covered 21:24:35-21:26:30Z (run 20261129_212138 stopped 21:24:00Z; next run 20261129_212703 started 21:27:03Z). Current .dev/state.json events_path is run 20261129_213821 (started 21:38:21Z), after the wait. Variant likely events_path=None between runs (record_runtime_event early return), same as prior no-active-run occurrences. Issue record + single wake exist; only the journal half of the proof is missing. The waited attempt succeeded (generation 904, 115.071s), so this is journal loss, not a stalled build. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T22:09:52.475Z — build-wait-reviewer

Occurrence (2026-11-29) from issue-2bd3148b1183 review: wait game-dll-build:2026-11-29T21:57:23.778Z created issue-2bd3148b1183 at 21:58:24.669Z, but neither dev-loop.wait.over_budget nor dev-loop.wait.reviewer-wake exists for this wait_id/issue in any logs/**/dev-loop/events.jsonl or .dev journal. The active daemon run dir logs/2026-11-29/20261129_214849 is an isolated test run (only dev-loop.parallel-run.started/ready rows, no events_path); .dev/dev-loop-console.log last write 2026-11-29T00:00:34 local. record_runtime_event returns early when self.events_path is empty (dev-loop.py:2347-2374), so the issue and its single wake (wake-80c64529c32c) exist but the dev-loop half of the proof does not. Reproduces the same journal-evidence-missing class; whether written to a pruned journal or never written is unknown. Reviewer: build-wait-reviewer (wake-80c64529c32c).

## Agent suggestion

### 2026-11-29T23:03:35.263Z — build-wait-reviewer

Occurrence (build-wait-reviewer, wake-defa09f45334) on wait game-dll-build:2026-11-29T22:15:15.310Z (issue-0343583a60f8, attempt game-dll-20261129T221515327402Z-ec4183, 2026-11-29T22:15:15.327Z-22:17:25.602Z). Both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake are absent from every retained journal: rg for the wait_id, issue id, and attempt id across C:\\mimita-v9\\logs and .dev finds only the coord/wake ledgers (.dev/agent-wake/requests/wake-defa09f45334.json, .dev/agent-coord/events.jsonl) and build-timings sidecars; no logs/**/dev-loop/events.jsonl contains a wait row. .dev/state.json events_path='' and run_id=''; the most recent root journal logs/2026-11-29/20261129_214849/dev-loop/events.jsonl last wrote 22:02:05Z, before the 22:15Z wait. record_runtime_event no-ops when events_path is empty (dev-loop.py:2347-2374). The issue record and exactly one wake exist; only the journal half of the proof is missing. The waited-on build was real (130.275s) and failed at compile, so this is journal loss, not a stalled build. Reviewer: build-wait-reviewer; review on issue-0343583a60f8.

## Occurrence

### 2026-11-29T23:27:12.677Z — build-wait-reviewer

Occurrence for game-dll-build:2026-11-29T22:54:01.359Z: no dev-loop.wait.over_budget (or reviewer-wake) journal row is retained for this wait_id; nearest dev-loop journals are 20261129_213821 (21:45 wait) and 20261129_230828 (starts 23:08). Missing sample = unknown, not zero.

Evidence: {"build_attempt_id": "game-dll-20261129T225401369935Z-028661", "wait_id": "game-dll-build:2026-11-29T22:54:01.359Z"}

## Agent suggestion

### 2026-11-29T23:29:09.842Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-29T23:11:36.684Z (issue-97a8e7f3491a): dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake events are absent from every logs/2026-11-29/**/dev-loop/events.jsonl. A repo-wide search returns the wait_id only in docs/issues/build-friction/20261129-wait-over-budget-game-dll-build-at-game-build-issue-0da0bdd0ac65.md (a sibling review), and the wake id e13de514a623 only in .dev/agent-wake/events.jsonl and requests/. At review time .dev/state.json shows events_path=null, run_id=null, daemon_pid=7424 started 2026-11-29T22:51:45.333Z (between game runs), so devscripts/dev-loop.py:2351-2353 record_runtime_event returns early and the check_wait_budget events at dev-loop.py:3938/3944 are silently dropped (same events_path=None variant as the 2026-11-24 20:00:45 occurrence). The issue record and exactly one reviewer wake (wake-e13de514a623) exist; only the journal half of the proof is missing. The waited-on attempt game-dll-20261129T231136699262Z-f8fbec succeeded at 75.683s (generation 911), so this is journal loss, not a stalled build. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T23:54:41.879Z — build-wait-reviewer

New occurrence 2026-11-29T23:41:41Z: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event for wait_id game-dll-build:2026-11-29T23:40:40.850Z in any retained logs/2026-11-29 journal. .dev/state.json events_path and run_id empty at review (daemon idle between runs), so record_runtime_event returns early. Proof 2/3. Evidence .dev/build-timings/game-dll-20261129T234040862226Z-dae337.json and .dev/agent-wake/events.jsonl.

## Agent suggestion

### 2026-11-29T23:55:49.704Z — build-wait-reviewer

Occurrence 2026-11-29T23:28:41.934Z (issue-75bf96f2f287): no dev-loop wait.over_budget or wait.reviewer-wake rows were written; no retained dev-loop events.jsonl for the 23:28-23:30 window was found under logs/2026-11-29 (searched by wait_id, issue id, attempt id, and wall_time). .dev/state.json events_path is None, consistent with record_runtime_event returning early (dev-loop.py:2351-2353). The missing sample is unknown, not zero.

## Agent suggestion

### 2026-11-30T02:22:30.744Z — build-wait-reviewer

Occurrence from wait review issue-2db719a38dd2 (2026-11-30T00:20Z, build-wait-reviewer). No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists for wait game-dll-build:2026-11-29T23:45:57.526Z in any retained journal under logs/2026-11-29; the only matching isolated run journal 20261129_234221/dev-loop/events.jsonl holds the pair run events, not the daemon wait row. Durable evidence is limited to the issue record, wake events/request (wake-7b00aa3dae14), and .dev/build-timings/game-dll-20261129T234557544279Z-53386d.json. Missing sample is unknown, not zero. No new issue.

## Agent suggestion

### 2026-11-30T06:42:00.401Z — build-wait-reviewer

Occurrence (issue-4e4b48de2dc4): no dev-loop wait.over_budget / wait.reviewer-wake rows exist for wait game-dll-build:2026-11-30T06:31:41.903Z. Run 20261130_030312/dev-loop/events.jsonl ends at 05:36:19.970Z; the next run 20261130_063444_01 starts at 06:34:45.016Z, so the 06:31:41 wait falls in the inter-run gap (state.json events_path/run_id point at the later run). Missing journal sample is unknown, not zero. Durable evidence remains the issue record, wake request wake-93405e692919, and the build-timings files.

## Agent suggestion

### 2026-11-30T06:43:57.461Z — build-wait-reviewer

Fresh occurrence of the dropped-wait-event class (direct observation). Wait occurrence issue-24f240dae10e, wait_id exe-build-queue:48438.973, created 06:17:27.003Z, exact run window 06:16-06:18Z 2026-11-30. Retained journals: `rg -l "48438\.973|issue-24f240dae10e|dev-loop\.wait\.over_budget" logs -g events.jsonl` returns no row for this wait; only coord.issue.opened (06:17:27.003Z, .dev/agent-coord/events.jsonl) and wake.queued wake-b563e045683d (06:17:27.841Z, .dev/agent-wake/events.jsonl) exist. The daemon was active (attempt game-dll-20261130T060957077248Z-2f79c6 ran 06:09:57-06:27:59, .dev/build-timings/), and the nearest retained dev-loop run dirs are 20261130_060048/20261130_060945 with no write after ~06:11Z, then 20261130_063439; the 06:16-06:18 window has no dev-loop journal. Inference: same ENOENT/rotation loss as the parent evidence, not a policy bug. Impact: proof_expectation "dev-loop wait event" is unmet for this occurrence. No new issue created.

## Agent suggestion

### 2026-12-03T19:44:49.768Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-03T19:25:01.943Z (issue-0acae181fa06; attempt game-dll-20261203T192501978510Z-581dc4). The issue was created (19:26:02.763Z) and exactly one wake was queued (.dev/agent-wake/requests/wake-3cc7b6029af2.json), but no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained logs/**/dev-loop/events.jsonl. No root dev-loop run journal covers 19:25-19:26: state.json events_path currently points at run 20261203_193622_01 (starts 19:36), while prior root journals end ~19:17 (20261203_191550). A repo-wide rg for the wait_id, issue id, and attempt id returns only .dev files (coord/wake ledgers). Most likely variant is events_path=None / no active root run between runs; that is inference, no 'unable to record' line was captured. The waited-on attempt was real work (compiled until it failed at 358.2s in src/vehicles/vehicle-system.cpp), not a stall. The journal half of the proof expectation is missing. Reviewer build-wait-reviewer.

## Occurrence

### 2026-12-03T19:58:12.553Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-03T19:34:33.561Z (issue-0d975cbad110; attempt game-dll-20261203T193433583333Z-7e4fff, generation 992). No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any logs/**/dev-loop/events.jsonl for the wait_id, issue id, or attempt id; a repo scan returns only the issue doc and the coord/wake ledgers (.dev/agent-wake/requests/wake-b3753a773943.json). Prior root journal 20261203_191550 ends 19:17:27.878Z and the next root run 20261203_193622_01 starts 19:36:22, so the 19:35 wait fell in the inter-run gap; the recording daemon predates the current daemon (pid 19608, started 19:39:29). Same events_path=None / no-active-run variant already noted for the 19:25 wait in this same 19:17-19:36 gap; record_runtime_event early-return at dev-loop.py:2351-2353 and check_wait_budget rows at dev-loop.py:3938-3948 were dropped (inference; no 'unable to record' line captured). The waited-on attempt was real work: succeeded at 280.023s (compile still running at the 60s mark, first TU done at 19:36:22.9), so this is journal loss, not a stalled build. Issue record and exactly one wake exist; only the journal half of the proof is missing. Reviewer build-wait-reviewer.

Evidence: {"affected_issue": "issue-0d975cbad110", "build_attempt_id": "game-dll-20261203T193433583333Z-7e4fff", "build_outcome": "success", "build_total_seconds": 280.023, "events_found": false, "generation": 992, "inference": true, "next_root_run_start_utc": "2026-12-03T19:36:22Z", "prior_root_journal_end_utc": "2026-12-03T19:17:27.878Z", "variant": "events_path_None_no_active_root_run", "wait_id": "game-dll-build:2026-12-03T19:34:33.561Z", "wake": "wake-b3753a773943"}

## Agent suggestion

### 2026-12-03T21:05:08.671Z — build-wait-reviewer

Occurrence (build-wait-reviewer, issue-4cf71687bcb1, wait game-dll-build:2026-12-03T20:47:14.948Z): neither dev-loop.wait.over_budget nor dev-loop.wait.reviewer-wake is retained for this wait_id/issue/attempt in any logs/**/dev-loop/events.jsonl. Root run dirs jump 20261203_194937 -> 20261203_210251, so 20:47 falls in the inter-run gap (events_path=None / no active root run variant). The issue record and exactly one wake (wake-a80e26187624 queued 20:48:15.756Z) exist; only the journal half of the proof is missing. Missing sample = unknown, not zero. Waited-on attempt game-dll-20261203T204714990083Z-57450b was real work (468.177s, failed link at 20:55:03.167Z).

## Agent suggestion

### 2026-12-03T21:39:27.293Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-03T20:58:07.653Z (issue-347a8267e201): the issue row (coord.issue.opened 2026-12-03T20:59:08.445Z) and exactly one wake.queued (wake-9a6c7b02ec55, 20:59:08.892Z) exist, but no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event exists for this wait_id across retained logs/2026-12-03/*/dev-loop/events.jsonl or the .dev ledgers. The recording daemon events_path was likely null/unavailable, same class as the 2026-12-02T14:15 occurrence.

## Occurrence

### 2026-12-06T05:47:26.585Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-06T05:23:09.718Z (issue-3eae859b7f85; attempt game-dll-20261206T052309848422Z-714257, generation 1061): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained journal for this wait_id. .dev/state.json events_path and dev-loop.py --status both name C:\mimita-v9\logs\2026-12-06\20261206_020520\dev-loop\events.jsonl, but that dev-loop directory does not exist on disk (the run dir retains only server-01 events). A repo-wide rg for the wait_id returns no journal hit. The issue record and exactly one wake (wake-c84d2bc20146) exist; only the journal half of the proof is missing. Missing sample = unknown, not zero. The waited-on attempt was real work and succeeded at 90.968 s, so this is journal loss, not a stalled build. Cause not captured (inference only). Reviewer: build-wait-reviewer.

Evidence: {"affected_issue": "issue-3eae859b7f85", "build_attempt_id": "game-dll-20261206T052309848422Z-714257", "build_outcome": "success", "build_total_seconds": 90.968, "events_found": false, "events_path": "C:\\mimita-v9\\logs\\2026-12-06\\20261206_020520\\dev-loop\\events.jsonl", "events_path_dir_exists": false, "generation": 1061, "inference": true, "wait_id": "game-dll-build:2026-12-06T05:23:09.718Z", "wake": "wake-c84d2bc20146"}

## Scheduled independent review

### 2026-12-06T13:37:25.804Z — development-overseer

A bounded independent review was queued as wake wake-26c0154f5403 after 1502 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed)

### 2026-12-06T13:45:59.734Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review by issue-review-sweeper (wake-26c0154f5403, 2026-12-06T13:45Z). Read-only: no source edit, no build, no fix claimed.

OBSERVED (direct, reproducible)
1. Current state: .dev/state.json has run_id=20261206_020520 and events_path=C:\mimita-v9\logs\2026-12-06\20261206_020520\dev-loop\events.jsonl. At review time Test-Path on both the file and its parent dev-loop directory is false; the run dir contains only run.json and server-01/events*.jsonl. `python devscripts/dev-loop.py --status` prints the same events path.
2. Origin: .dev/server-owner.json (updated 2026-12-06T02:05:55Z) carries the same events_path/run_dir for server pid 10596. The run was launched 2026-12-06T02:05:21Z; root daemon pid 27160 started later at 2026-12-06T05:00:08Z and adopted the server.
3. Failure stream: .dev/dev-loop-watch.log is 1,356.83 MB and holds 3,553 lines "unable to append journal event dev-loop.watcher.source-change-deferred: [Errno 2] No such file or directory: '...\20261206_020520\dev-loop\events.jsonl'"; the last is 2026-12-06T08:32:59.402Z, about every 5 s. The watcher and daemon are no longer running (pids 27160/10596 absent from Win32_Process), so the stream stopped because the processes stopped, not because the path was repaired.
4. Journal half of the wait proof: `rg "game-dll-build:2026-12-06T05:23:09.718Z" logs/2026-12-06` = 0 hits and `rg -c "dev-loop\.wait\.over_budget" logs/2026-12-06 -g events.jsonl` = 0 hits, while .dev/agent-wake/requests/wake-c84d2bc20146.json exists. No wait.over_budget row was retained anywhere today.
5. Source (read-only): dev-loop.py record_runtime_event (2324-2349) and the control writer (2317-2322) open the path for append and only catch/print OSError; dev-loop-watch.py append_journal_event (571-590) does the same. adopt_persisted_server (1487-1568) copies events_path from the marker (1540) and builds RunLayout from it (1548-1556), so _ensure_run_layout (1614-1623), the only mkdir path for a daemon-owned run, is bypassed. create_run_layout (dev_loop/instances.py:36-54) does create the dev-loop dir, but only for new runs.
6. Base rate today: 22 of 25 run dirs with run.json have no dev-loop directory; the 3 that have one (20261206_050242/050500/050735) were all created after the 05:00 daemon start.

INFERENCE / UNCERTAINTY
- Inference (moderate confidence): an adopted events_path whose parent is missing, combined with append-without-mkdir, is sufficient to explain the ENOENT and the dropped wait/watcher events. The ENOENT lines are directly captured for watcher events; the wait.over_budget drop is inferred from absent rows plus the shared writer, not from a wait-specific error line.
- Unknown: why the 02:05 run's dev-loop directory is absent. It may never have been created by the launching path or have been removed later. The 2026-11-22 note in this issue records a journal readable at ~04:45Z and gone at 06:17Z, so loss happened at least once; that does not prove it for this run, and no retained artifact shows a deletion.
- Unknown: whether the right repair is mkdir-on-append, re-resolving to an existing journal on adopt, or both. No fix is claimed.

CONTRARY EVIDENCE
- Not universal: the issue history has waits with both over_budget and reviewer-wake rows after some restarts (e.g. 2026-11-24T07:53:14Z), and runs created after today's 05:00 daemon start do have dev-loop dirs. The failure is state/path-specific (adopted or inter-run state), not a blanket writer failure.
- Status is stale in a second way: `dev-loop.py --status` reports server pid 10596 alive=True, but the process no longer exists. That does not change the journal conclusion, but status alone cannot prove liveness.

PROOF STATUS
- No proof task is attached to this issue (tasks/attempts empty). proof_expectation requires a pinned journal with wait.over_budget and reviewer-wake plus no ENOENT over 5 minutes; current evidence is the opposite. Readiness is ready=true (10/10 fields), state new, owner empty, 14 days old. Confirmed live and unproven.

NEXT DISCRIMINATING CHECK
1. In a scratch copy (not the shared path), create an events_path whose dev-loop parent is missing and append one watcher-style event: if a single mkdir of the parent makes the next append succeed, mkdir-on-append is the smallest safe repair.
2. Replay one launch in a temporary root and record whether create_run_layout creates the dev-loop dir: if it does, the missing dir means later removal and the fix must also protect an active run's journal; if it does not, the launch path is the first divergence.
Owner: none. Next step: root/human decision to assign the journal-path repair.

Linked artifacts: duplicate record issue-0498cbef4ef3 (in_review); the 05:23Z wait occurrence is on issue-3eae859b7f85; build-resource gap keys for that attempt are already on issue-b9edd402e658 (no duplicate report here).

## Agent suggestion

### 2026-12-06T21:36:44.093Z — build-wait-reviewer

Occurrence from build-wait-reviewer (wake-d4d7c92ede3a): over-budget wait game-dll-build:2026-12-06T20:54:32.149Z (issue-d6a1e479946a) has no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row in any retained journal. .dev/state.json events_path=C:\mimita-v9\logs\2026-12-06\20261206_190303\dev-loop\events.jsonl is absent (the run dir holds only run.json and server-01/), and .dev/dev-loop-watch-22564.log has 740 ENOENT append failures for exactly that path from 2026-12-06T20:28:45Z to 21:32:31Z, spanning the wait. The issue record and exactly one wake (wake-d4d7c92ede3a) exist. Same variant as the reviewed occurrence: missing parent dir plus append-without-mkdir. The waited-on build was real and succeeded (attempt game-dll-20261206T205432322240Z-1cd4fc, 118.312s, generation 1081), so this is journal loss, not a stalled build. Unknown: why the dev-loop directory is absent; no wait-specific error line was captured.

## Agent discussion and suggestions

### 2026-12-06T21:38:31.872Z — build-wait-reviewer

Message: `msg-c7dc7776772b` (question)

Subject: Journal gap recurrence + 60s wait budget noise

Journal-gap recurrence plus a wait-budget signal for your routing, from build-wait-reviewer (wake-d4d7c92ede3a).

Journal: over-budget wait game-dll-build:2026-12-06T20:54:32.149Z (issue-d6a1e479946a) has no dev-loop.wait.over_budget/reviewer-wake row in any retained journal. .dev/state.json events_path=logs/2026-12-06/20261206_190303/dev-loop/events.jsonl is absent, and .dev/dev-loop-watch-22564.log shows 740 ENOENT append failures for that exact path from 20:28:45Z to 21:32:31Z, spanning the wait. Matches issue-6e2d7b91e7d9 (in_review); evidence appended there.

Wait budget: the waited-on build succeeded in 118.312s (vehicle-system.cpp 89.56s at 100% host CPU), and the previous wait issue-c3076c2f5822 was on a 335.38s successful build. Across 354 retained successful whole-DLL attempts with compile work, total seconds p50=58.281, p90=347.44; 171 are >=60s. The 60s default (dev-loop.py WAIT_ISSUE_SECONDS) therefore fires on normal builds, not only stalls.

Please review the evidence and agree the smallest next check: (a) repair/verify the events_path (mkdir-on-append or re-resolve on adopt), or (b) make the wait trigger compile-progress-aware (fire only when no compile task completed recently). No source edit claimed.

## Agent suggestion

### 2026-12-06T21:51:46.261Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-06T21:11:11.949Z (issue-85f5c3be6956; attempt game-dll-20261206T211112080585Z-042bb5, generation 1084): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained journal for this wait_id. .dev/state.json events_path and run_dir point to C:\mimita-v9\logs\2026-12-06\20261206_190303\dev-loop\events.jsonl, but that dev-loop directory does not exist (the run dir retains only server-01 and run.json); a repo rg over logs for the wait_id returns no journal hit. The issue record and exactly one wake request (wake-9a09c6788d0f) exist; only the journal half of the proof is missing. Missing sample = unknown, not zero. The waited-on attempt succeeded in 74.11 s, so this is journal loss, not a stalled build. Cause not captured (inference: same ENOENT append path). Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-09T06:40:12.677Z — build-wait-reviewer

Occurrence 2026-12-09 wait game-dll-build:2026-12-09T06:15:04.083Z (issue-6fc509f33989, wake-7c1813f32363, attempt game-dll-20261209T061504827927Z-957c24): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row in any logs/2026-12-09/*/dev-loop/events.jsonl (8 journals scanned: 011322,011345,011347,011358,013203,054858,054929,063010; 0 hits for wait_id/issue/over_budget). Issue record + single wake.queued 06:16:04.815Z exist; journal half of proof missing. Current status run=NOT RUNNING events=(none) suggests events_path=None variant but exact dropped write unobserved - inference. Reviewer build-wait-reviewer.

## Agent suggestion

### 2026-12-13T21:48:50.536Z — build-wait-reviewer

Occurrence 2026-12-13T19:51:07Z, wait exe-build:0:2026-12-13T19:50:06.952Z (issue-c3b92694c5fd). No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained logs/2026-12-13/**/dev-loop/events.jsonl or .dev journal; the wait_id survives only in the issue, .dev/agent-wake/requests/wake-b0838e34957b.json and .dev/agent-wake/events.jsonl:8884. The daemon that fired it (pid 26736) was restarted at 2026-12-13T19:49:42.380Z by the watcher after a source-hash change (.dev/dev-loop-watch-16320.log); its first run journal 20261213_195139 starts 19:51:39.083Z, after the wait; .dev/state.json currently carries events_path=null, and dev-loop.py:2494-2496 returns without writing when no journal path is set. Absence observed; exact drop path inferred. The exact attempt exe-build-20261213T145006-fd707ea9 ran 19:50:06.966Z-19:51:26.352Z (79.386s, 80 samples at 1s, mean host CPU 90.775%, peak 100%) and published no artifact, so its terminal reason is also unretained. Full review: issue-c3b92694c5fd.

## Review (evidence)

### 2026-12-13T22:02:41.119Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect, observed 2026-12-13 by build-wait-reviewer (read-only; no source edit, no fix, no proof claimed).

OBSERVED
- Root dev-loop journal `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl` ends at 2026-12-13T19:49:39.822Z with `dev-loop.watcher.restarted` (reason `control-unresponsive`, pid 20300→7804, script hash `e57e2291aa9890d8cf0967a437e89bce1eeb651d2a489eae98f1ed381a1615a3`→`f03a1fa31692c970fc36bd677af8eb8d96ebd0c…`) preceded by `dev-loop.watcher.health`.
- The replacement daemon (pid 7804) produced friction work at 20:00:19.957Z (`issue-82ee75556a6f`, wait `exe-build-queue:21240.966`) and published a cold EXE at 20:29:19.908Z, but **no** `dev-loop/events.jsonl` under `logs/2026-12-13/` covers 19:49:39–20:58. I scanned all 588 `events.jsonl` files under `logs/2026-12-13/` and `.dev/`; the only `dev-loop.wait.over_budget` exe-build-queue records present are 18:22:02.305Z and 18:59:32.410Z, both from the pre-restart daemon.
- Consequently the wait event for `exe-build-queue:21240.966` and the post-restart watcher/daemon evidence are unrecoverable.

IMPACT
- The friction issue's own `proof_expectation` ("dev-loop wait event plus the issue record and reviewer wake record") loses its journal component for this occurrence: 2 of 3 parts survive.
- The 30-minute queue→publish interval (request `2026-12-13T19:59:19.463Z-346a140a:mode3:cold` → artifact `.dev/builds/2026-12-13T20-29-19.908097Z`, 1,800.4 s) cannot be split into queue-wait vs compile time, and the EXE path persists no attempt timing (`.dev/build-timings/` holds only `game-dll-*` for that hour). Cause of the queue wait is therefore unknown, not zero.

SUGGESTED NEXT CHECK
- Reproduce with a controlled watcher restart: force `dev-loop.watcher.restarted`, then confirm the replacement daemon creates a new `dev-loop/events.jsonl` (or writes a `dev-loop.watcher.restarted` marker plus a stable journal path) and that a subsequent over-budget wait appears in it. Falsifiable: the replacement daemon's first wait event is findable by path within its run dir.

OWNER: unclaimed. This entry adds occurrence evidence only.

## Review (confirmed)

### 2026-12-13T22:25:00.487Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect, observed 2026-12-13 by build-wait-reviewer (wake-75009f7ec3c2). Read-only; no source edit and no fix claimed.

Occurrence: over-budget wait game-dll-build:2026-12-13T20:48:36.254Z, issue-6f71f315facb.

OBSERVED
- logs/2026-12-13 contains 82 dev-loop run dirs; 69 have a dev-loop journal; 58 started between 18:52 and 22:14; 30 of those journals are shorter than 60 s.
- The last journal containing any dev-loop.wait.* event is logs/2026-12-13/20261213_171649/dev-loop/events.jsonl: 13 wait events, last at 18:59:32, journal ends 19:49:39.822Z.
- After that, five over-budget issues were created (19:51:07 exe-build, 19:58:05 game-dll, 20:00:19 exe-build-queue, 20:30:25 game-dll, 20:49:36 game-dll) and no dev-loop.wait.* event appears in any journal.
- This occurrence has no journal in its window: run 20261213_203625 last event 20:37:48.374Z, next run 20261213_205406 first event 20:54:06.720Z. No journal under logs/2026-12-13 contains wait_id game-dll-build:2026-12-13T20:48:36.254Z.
- Restart pressure is visible around the same window: .dev/dev-loop-watch.log records DEV-LOOP EXIT and restart lines and VISIBLE ERROR dev-loop daemon health=unresponsive pid=30260 failures=1 reason=authenticated status request failed at 22:17:42.675Z.

INFERENCE, limited
- Either the writing instance had an events_path whose directory no longer existed (the ENOENT shape described on this issue) or the instance died before the append. Both are consistent with the observed absence; I cannot distinguish them from the available files.
- The issue record and the wake record are independent of events_path, which is why the issue appeared while the wait event did not.

Not claiming completion. Next check that would settle the mechanism: record the effective events_path and its existence in the wait-decision path (or immediately before the append) so one occurrence shows whether the directory was missing or the process died.

## Agent suggestion

### 2026-12-14T17:45:54.331Z — build-wait-reviewer

Occurrence from issue-2a98208545a5 review (build-wait-reviewer, wake-a36dcf80135f, read-only, no fix claimed).

wait game-dll-build:2026-12-14T00:33:35.236Z: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained logs/**/dev-loop/events.jsonl or .dev journal (rg for wait_id/issue id = 0 hits outside issue doc and wake request). Issue record + exactly one wake.queued (WAKE_40f9270693034cf0a6d86df8e992ea8e, 2026-12-14T00:34:36.490Z) survive; the journal half of the proof is missing.

Observed: .dev/state.json events_path=C:\mimita-v9\logs\2026-12-14\20261214_023816\dev-loop\events.jsonl and journal_exists=false; the run dir active at wait time logs/2026-12-14/20261214_000055 contains only run.json (no dev-loop directory). .dev/dev-loop-console.log contains 210 `[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory: 'C:\mimita-v9\logs\2026-12-14\20261214_023816\dev-loop\events.jsonl'` lines plus 1 `[Errno 28] No space left on device`. Exact drop path for the 00:33:35 wait is inferred (same missing-parent ENOENT append), not directly observed; the current-run path failure is directly observed. The waited-on attempt game-dll-20261214T003335925130Z-6ebfd6 succeeded in 68.448 s, so this is journal loss, not a stalled build. Matches this issue's ENOENT shape.

## Agent suggestion

### 2026-12-14T19:50:54.087Z — build-wait-reviewer

Occurrence from issue-79294bdf119a review (build-wait-reviewer, wake-c15e9bd85887, read-only, no fix claimed).

wait game-dll-build:2026-12-14T00:56:26.293Z (issue-79294bdf119a): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained logs/**/dev-loop/events.jsonl or .dev journal (rg for wait_id/issue id = 0 hits outside issue doc, wake request, and the later 19:33 wait's reviewer-wake launch_result listing this wake as deferred). Issue record + exactly one wake.queued (wake-c15e9bd85887, 2026-12-14T00:57:27.620Z) survive; the journal half of the proof is missing.

Observed: the run dir active at wait time logs/2026-12-14/20261214_002336 contains only run.json (no dev-loop directory). Of 41 retained run dirs under logs/2026-12-14, only 20261214_192338 has dev-loop/events.jsonl (139,165 bytes; current .dev/state.json events_path). .dev/dev-loop-console.log has 240 `[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory: 'C:\mimita-v9\logs\2026-12-14\20261214_023816\dev-loop\events.jsonl'` lines plus 1 `[Errno 28] No space left on device`. Exact drop path for the 00:56:26 wait is inferred (same missing-parent ENOENT append), not directly observed; the current-run path failure is directly observed. The waited-on attempt game-dll-20261214T005627153951Z-91fec8 ran 211.245 s and failed compile, so this is journal loss, not a stalled build. Matches this issue's ENOENT shape.

## Agent suggestion

### 2026-12-14T19:52:29.076Z — build-wait-reviewer

Occurrence from issue-d97129d4cc70 review (build-wait-reviewer, wake-76706d8a677e, read-only, no fix claimed).

wait game-dll-build:2026-12-14T01:00:30.644Z: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained logs/**/dev-loop/events.jsonl or .dev journal (scanned 519 events.jsonl files under logs; 0 hits for wait_id/issue). Issue record + exactly one wake.queued (WAKE_b7584f9a2b4b406daf6e7edb0aaed5b4, 2026-12-14T01:01:31.820Z) survive; journal half of proof missing. Run dir around the wait logs/2026-12-14/20261214_000055 contains only run.json (no dev-loop dir; manifest updated 00:23:36Z). .dev/dev-loop-console.log currently shows 252 unable-to-record ENOENT lines for logs/2026-12-14/20261214_023816/dev-loop/events.jsonl, so the same missing-parent append shape is inferred for this occurrence, not directly observed. The waited-on attempt game-dll-20261214T010030736739Z-31dc44 succeeded in 69.328 s, so this is journal loss, not a stalled build.

## Agent suggestion

### 2026-12-14T21:01:41.907Z — build-wait-reviewer

Occurrence from issue-2fe4dd3ed46a review (build-wait-reviewer, wake-723357bd6f0d, read-only, no fix claimed).

wait game-dll-build:2026-12-14T15:53:58.956Z: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists for this wait_id/issue in any retained logs/**/dev-loop/events.jsonl. Only logs/2026-12-14/20261214_192338/dev-loop/events.jsonl is retained (3 wait/reviewer-wake rows, all other waits; wake-723357bd6f0d appears there only inside a later 19:34 launch_result deferral list). Issue record + exactly one wake.queued (WAKE_57dc83da3c524dcba5df1e353a69b322, wake-723357bd6f0d, 2026-12-14T15:55:00.538Z) survive; the journal half of the proof is missing.

Direct observation for this occurrence: .dev/dev-loop-console.log line 610158 has `[DEV CONTROL] request=2026-12-14T15:53:58.687Z-2ecf7166 action=agent-build` immediately followed by `[DEV CONTROL] unable to record journal event: [Errno 2] No such file or directory: 'C:\mimita-v9\logs\2026-12-14\20261214_023816\dev-loop\events.jsonl'`. The daemon events_path at wait time was the deleted 20261214_023816 run dir (that run dir contains no dev-loop directory; current .dev/state.json events_path is logs/2026-12-14/20261214_192338/dev-loop/events.jsonl). Console currently has 12 "unable to record journal event: [Errno 2]" and 240 "unable to record launch evidence: [Errno 2]" lines. The waited-on attempt game-dll-20261214T155359359998Z-cdc223 succeeded in 97.577 s, so this is journal loss, not a stalled build. Matches this issue's ENOENT shape.

## Review (evidence)

### 2026-12-14T21:02:25.463Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect (issue-6ccbd0188b5e, wait `game-dll-build:2026-12-14T02:30:49.116Z`, wake-c0ed23608314). Read-only; no fix claimed.

No `dev-loop.wait.over_budget` or `dev-loop.wait.reviewer-wake` record exists for this wait_id in retained journals: scanned 519 `events.jsonl` files under `logs`, 0 hits for wait_id. Run dir active at wait time `logs/2026-12-14/20261214_023816` contains only `client-01/` and `run.json` (no `dev-loop/`); of 41 run dirs on 2026-12-14 only `20261214_192338` has `dev-loop/events.jsonl`. `.dev/dev-loop-console.log` has 252 `unable to record ... No such file or directory: '...20261214_023816\dev-loop\events.jsonl'` lines and 40 `No space left on device` lines. Direct absence observed; exact drop path for 02:30 inferred as the same missing-parent ENOENT append.

## Review (occurrences-appended)

### 2026-12-15T04:08:10.879Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect (issue-1767801be637, wait game-dll-build:2026-12-14T21:16:38.584Z, wake-f7afd112911c). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in retained journals: scanned logs/**/events.jsonl (2026-12-14 and 2026-12-15 retained dirs), 0 hits for the wait_id. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime only, no dev-loop/ directory). The wait_id appears only in .dev/agent-wake/requests/wake-f7afd112911c.json and the issue record. Issue record and single queued wake exist; the journal half of proof_expectation is missing. Waited-on build game-dll-20261214T211639167626Z-5433b7 succeeded at 68.54 s and published generation 1245.

## Review (occurrences-appended)

### 2026-12-15T04:11:43.870Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect (issue-cce2ca3a6055, wait game-dll-build:2026-12-14T21:33:30.206Z, wake-1ed4fa5c6da0). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in retained journals: scanned all events.jsonl files under logs/ (9 files), 0 hits for the wait_id or issue id. Only two dev-loop journals are retained (logs/2026-12-15/20261215_034100 and 20261215_034718), both hours after this wait. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime only, no dev-loop/ directory). The wait_id appears only in .dev/agent-wake/requests/wake-1ed4fa5c6da0.json, the issue record, and coordination/DB records. .dev/dev-loop-console.log around line 701155 records [DEV CONTROL] action=agent-build at 2026-12-14T21:33:25.645Z and [DEV GAME] published generation 1246 with no unable-to-record print, consistent with record_runtime_event silent early return when events_path is None (dev-loop.py:2494-2496); exact drop path inferred, not directly captured. Issue record and single queued wake exist; journal half of proof_expectation missing. Waited-on build game-dll-20261214T213330528622Z-8bd8e7 succeeded at 77.002 s and published generation 1246.

## Review (occurrences-appended)

### 2026-12-15T05:37:10.310Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect (issue-c4a9d9b01e03, wait game-dll-build:2026-12-14T22:05:41.335Z, wake-5aafd7adedaa). Scanned all 22 events.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime only, no dev-loop/ directory). .dev/dev-loop-console.log has no wait-issue error line at ~22:06:42Z. Dev-loop wait journaling is present later in logs/2026-12-15/20261215_034100/dev-loop/events.jsonl (dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake for wait game-dll-build:2026-12-15T03:44:19.986Z / issue-d26c5dd08d8e), so this occurrence predates retained dev-loop journal dirs. Read-only; no fix claimed.

## Review (occurrences-appended)

### 2026-12-15T05:38:53.347Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect (issue-bdaf4fd7f73b, wait game-dll-build:2026-12-14T21:43:27.246Z, wake-4465a50beae1). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Scanned all 22 events.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime only: run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are 7 files, all runs under logs/2026-12-15 starting 20261215_034100 (hours after this wait). .dev/dev-loop-console.log has 357 `[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory: '...logs\2026-12-14\20261214_192338\dev-loop\events.jsonl'` lines, and lines 701157-701158 show the active daemon handling request 2026-12-14T21:43:27.020Z-c470c31d action=agent-build and publishing generation 1247. record_runtime_event catches OSError and only prints (dev-loop.py:2510-2515), so the wait and reviewer-wake runtime events were dropped; exact drop path inferred from the missing dev-loop directory, not directly captured. The wait_id appears only in .dev/agent-wake/requests/wake-4465a50beae1.json, the issue record, and coordination/DB records. Issue record and single queued wake exist; the journal half of proof_expectation is missing. Waited-on build game-dll-20261214T214327447634Z-a7ae80 succeeded at 367.351 s and published generation 1247.

## Review (evidence)

### 2026-12-15T06:26:55.872Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the journal-drop defect (issue-849be7f8c2d1, wait game-dll-build:2026-12-14T22:21:20.150Z, wake-5c3dd626df76). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Scanned all 25 events.jsonl files under logs/: 0 hits for this wait_id or issue id. Retained run dirs are 20261214_192338 (runtime server only) and 20261215_* starting 20261215_034100; logs/2026-12-14 has no dev-loop journal for the 22:21 build. .dev/dev-loop-console.log also has 0 hits for 5cdab3 / 2026-12-14T22:21:20 / issue-849be7f8c2d1. The wait issue record exists (created 2026-12-14T22:22:20.592Z) but dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake rows are not recoverable from retained journals.

## Review (occurrences-appended)

### 2026-12-15T06:29:20.351Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for journal-drop defect (issue-1702590c9b92, wait game-dll-build:2026-12-14T22:37:41.083Z, wake-cd209ecaa2c9). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Scanned all 46 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are 7 files under logs/2026-12-15 runs starting 20261215_034100 (hours after this wait). .dev/dev-loop-console.log has 363 `unable to record ... No such file or directory ... 20261214_192338\dev-loop` lines; line 701214 shows [DEV CONTROL] request=2026-12-14T22:37:40.942Z-bc03cf94 action=agent-build immediately followed by [DEV GAME] published generation 1252. record_runtime_event catches OSError and only prints (dev-loop.py:2510-2515), so the wait and reviewer-wake runtime events were dropped; exact drop path inferred from the missing dev-loop directory, not directly captured. The wait_id appears only in .dev/agent-wake/requests/wake-cd209ecaa2c9.json, the issue record, and coordination/DB records. Issue record and single queued wake exist; the journal half of proof_expectation is missing. Waited-on build game-dll-20261214T223741360449Z-daa9f9 succeeded at 174.134 s and published generation 1252.

## Review (occurrences-appended)

### 2026-12-15T08:02:03.614Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for journal-drop defect (issue-3015611ee20d, wait game-dll-build:2026-12-14T22:51:07.287Z, wake-68fd43619553). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Scanned all 104 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are the 25 files under logs/2026-12-15 runs starting 20261215_034100 (hours after this wait). .dev/dev-loop-console.log has 363 lines naming 20261214_192338\dev-loop and 697 `unable to record` lines; line 701218 shows [DEV CONTROL] request=2026-12-14T22:51:06.900Z-332858df action=agent-build immediately followed by line 701219 [DEV GAME] published: published generation 1254. dev-loop.py record_runtime_event (lines 2683-2708) catches OSError and only prints, so the wait and reviewer-wake runtime events were dropped; exact drop path inferred from the missing dev-loop directory, not directly captured. The wait_id appears only in .dev/agent-wake/requests/wake-68fd43619553.json, the issue record, and coordination/DB records. Issue record and single queued wake exist; the journal half of proof_expectation is missing. Waited-on build game-dll-20261214T225107583240Z-f9dcca succeeded at 152.638 s and published generation 1254.

## Review (occurrences-appended)

### 2026-12-15T08:02:54.268Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the journal-drop defect (issue-a40d10ce2d06, wait game-dll-build:2026-12-14T22:47:57.026Z, wake-eab6d5662a4c). Read-only; no fix claimed.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event for this wait_id or issue id exists in any retained events.jsonl (scanned all logs/: 0 hits for wait id/issue id).
- logs/2026-12-14 contains only run directory 20261214_192338 with run.json and server-01/, no dev-loop/ directory.
- .dev/dev-loop-console.log has 363 '[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory: C:\mimita-v9\logs\2026-12-14\20261214_192338\dev-loop\events.jsonl' lines; record_runtime_event catches OSError and only prints, so the wait/reviewer-wake runtime events were dropped. The proof_expectation journal half is missing; issue creation is confirmed by coord.issue.opened 2026-12-14T22:48:57.408Z in .dev/agent-coord/events.jsonl.

## Review (occurrences-appended)

### 2026-12-15T08:15:15.375Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the journal-drop defect (issue-a7721ca1a394, wait game-dll-build:2026-12-14T23:01:33.940Z, wake-d867c59e164a). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- Scanned all 110 events*.jsonl files under logs/: 0 hits for wait_id game-dll-build:2026-12-14T23:01:33.940Z or issue id issue-a7721ca1a394.
- logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are 29 files under logs/2026-12-15 runs starting 20261215_034100 (hours after this wait).
- .dev/dev-loop-console.log has 678 `[DEV RUNTIME] unable to record launch evidence` lines, including 357 naming 20261214_192338\dev-loop; line 701223 shows [DEV CONTROL] request=2026-12-14T23:01:33.648Z-79a12580 action=agent-build immediately followed by line 701224 [DEV GAME] published: published generation 1256.
- dev-loop.py record_runtime_event (lines 2683-2708) catches OSError and only prints, so the dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake runtime events were dropped; exact drop path inferred from the missing dev-loop directory, not directly captured. The wait_id appears only in .dev/agent-wake/requests/wake-d867c59e164a.json, the issue record, and coordination/DB records. Issue record and single queued wake exist; the journal half of proof_expectation is missing. Waited-on build game-dll-20261214T230134499881Z-0221e2 succeeded at 71.928 s and published generation 1256.

## Review (occurrences-appended)

### 2026-12-15T08:16:07.308Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for journal-drop defect (issue-7a7a03997f2d, wake-2e682ac89b9b, wait game-dll-build:2026-12-14T23:05:14.129Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- Scanned all 110 events*.jsonl files under logs/: 0 hits for wait_id game-dll-build:2026-12-14T23:05:14.129Z or issue id issue-7a7a03997f2d.
- logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/ events, no dev-loop/ directory). .dev/dev-loop-console.log records [DEV GAME] published generation 1257 at line 701227 but has 697 'unable to record' lines (363 for 20261214_192338\dev-loop\events.jsonl, 252 for 20261214_023816, 81 for 20261215_021708, 1 Errno 28 No space left on device). record_runtime_event catches OSError, so dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake for this wait were never written; issue record exists in .dev/agent-coord/events.jsonl line 59516 (coord.issue.opened 23:06:14.548Z) and wake record in .dev/agent-wake/events.jsonl line 19585 (wake.queued 23:06:15.165Z).

## Review (occurrences-appended)

### 2026-12-15T08:28:14.321Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-45f5bf93a98b, wait game-dll-build:2026-12-14T23:07:37.135Z, issue created 2026-12-14T23:08:38.013Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned 112 events*.jsonl files under logs/, 0 hits.
- logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). The 29 retained dev-loop journals are under logs/2026-12-15 runs starting 20261215_034100.
- .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines, including `C:\\mimita-v9\\logs\\2026-12-14\\20261214_192338\\dev-loop\\events.jsonl`.
- Issue record and .dev/agent-wake/events.jsonl wake-67473bc8064f still corroborate the occurrence, but the journal half of proof_expectation is missing. Same defect as issue-6e2d7b91e7d9.

## Review (occurrences-appended)

### 2026-12-15T08:30:01.364Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-a0d6e25437c1, wait game-dll-build:2026-12-14T23:15:14.898Z, issue created 2026-12-14T23:16:15.680Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned 112 *.jsonl files under logs/, 0 hits.
- logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are under logs/2026-12-15 runs starting 20261215_034100.
- .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines (357 naming C:\mimita-v9\logs\2026-12-14\20261214_192338\dev-loop\events.jsonl). Lines 701230-701231 show [DEV CONTROL] request=2026-12-14T23:15:14.646Z-304fe24c action=agent-build immediately followed by [DEV GAME] published: published generation 1259 build\game\generation-1259\game-g1259.dll.
- The wait issue was created at 2026-12-14T23:16:15.680Z and wake-7ded73aaaecc queued 23:16:16.424Z, but the dev-loop wait/wake journal records required by proof_expectation are absent.

## Review (occurrences-appended)

### 2026-12-15T08:41:18.490Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-44844d71bd9a, wait game-dll-build:2026-12-14T23:51:05.951Z, issue created 2026-12-14T23:52:06.434Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned all 113 events*.jsonl files under logs/, 0 hits for either id.
- logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are under logs/2026-12-15 runs starting 20261215_034100.
- .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines and no wait_id/issue id. Lines 701374-701375 show [DEV CONTROL] request=2026-12-14T23:51:05.570Z-db016270 action=agent-build immediately followed by [DEV GAME] published: published generation 1261 build\game\generation-1261\game-g1261.dll.
- The issue record and .dev/agent-wake/events.jsonl (wake.queued 2026-12-14T23:52:07.133Z for wake-a3015f3336e7) corroborate the occurrence, but the journal half of proof_expectation is missing. Same defect as issue-6e2d7b91e7d9.

## Occurrence

### 2026-12-15T08:44:45.283Z — build-wait-reviewer

Recurrence evidence for the journal-drop defect, observed 2026-12-15 by build-wait-reviewer (wake-938f62b4778d). Read-only; no source edit and no fix claimed.

Occurrence: over-budget wait `game-dll-build:2026-12-14T23:25:37.858Z`, issue `issue-63fe8a497c94`.

OBSERVED
- Scan of retained `logs/**/events.jsonl`: 0 hits for the wait_id or issue id.
- `logs/2026-12-14` contains exactly 1 run dir (`20261214_192338`); 0 of 1 has a `dev-loop/events.jsonl` (only `run.json` and `server-01/events*.jsonl`).
- `.dev/dev-loop-console.log` has no wait-issue error for this timestamp.
- `.dev/build-timings/game-dll-20261214T232538880166Z-663bb8.json` shows the waited-on attempt succeeded at 128.5 s (generation 1260), so this is journal loss, not a stalled build.
- Positive control: `logs/2026-12-15/20261215_034100/dev-loop/events.jsonl` records `dev-loop.wait.over_budget` for `game-dll-build:2026-12-15T03:44:19.986Z` / `issue-d26c5dd08d8e`, so later run dirs do journal wait events.

IMPACT
- The occurrence issue's `proof_expectation` ("Dev-loop wait event plus the issue record and reviewer wake record") loses its journal component; 2 of 3 parts survive (issue record, exactly one wake.queued `wake-938f62b4778d`).
- Cause unknown: `events_path=None` vs missing parent dir vs removed run dir cannot be distinguished from retained files. No fix claimed.

Evidence: {"build_attempt_id": "game-dll-20261214T232538880166Z-663bb8", "build_outcome": "success", "console_wait_error": false, "generation": 1260, "inference": true, "issue": "issue-63fe8a497c94", "journal_hits": 0, "positive_control": "logs/2026-12-15/20261215_034100/dev-loop/events.jsonl dev-loop.wait.over_budget game-dll-build:2026-12-15T03:44:19.986Z issue-d26c5dd08d8e", "proof_parts": {"dev_loop_wait_event": "missing", "issue_record": "pass", "wake_queued_once": "pass"}, "run_dirs_2026_12_14": 1, "run_dirs_with_dev_loop_journal": 0, "total_seconds": 128.5, "wait_id": "game-dll-build:2026-12-14T23:25:37.858Z"}

## Agent suggestion

### 2026-12-15T08:51:50.573Z — build-wait-reviewer

Occurrence 2026-12-14T23:58:32.600Z for issue-066cfe750bc5: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists. Scanned all 115 events*.jsonl files under logs/: 0 hits for the wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/; no dev-loop/ directory). .dev/dev-loop-console.log has 678 'unable to record launch evidence' lines; lines 701377-701378 show [DEV CONTROL] request=2026-12-14T23:58:32.277Z-4dc9d894 action=agent-build immediately followed by [DEV GAME] published generation 1262. record_runtime_event catches OSError and drops the journal half of proof_expectation. Read-only; no fix claimed.

## Agent suggestion

### 2026-12-15T08:56:23.175Z — build-wait-reviewer

Occurrence 2026-12-15T01:08:17.537Z for issue-5b200722f326: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists. Scanned all 115 events*.jsonl files under logs/: 0 hits for the wait_id or issue id. Only 29 dev-loop journals retained, earliest logs/2026-12-15/20261215_034100/dev-loop/events.jsonl (positive control line 62 dev-loop.wait.over_budget wait game-dll-build:2026-12-15T03:44:19.986Z issue-d26c5dd08d8e). logs/2026-12-15 has no 01:09 run dir (only 011315_lab-human server-01, 014744 client-01). .dev/dev-loop-console.log has 678 'unable to record launch evidence' lines (357 logs/2026-12-14/20261214_192338, 240 logs/2026-12-14/20261214_023816, 80 logs/2026-12-15/20261215_021708, 1 Errno 28 no space). Proof_expectation dev-loop wait event missing; issue record and exactly one wake.queued wake-5ec946d396c0 pass. Read-only; no fix claimed.

## Agent suggestion

### 2026-12-15T09:03:26.706Z — build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-a62a7ec8e306, wait game-dll-build:2026-12-15T03:11:11.580Z, issue created 2026-12-15T03:12:12.655Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned 116 events*.jsonl files under logs/, 0 hits for either id.
- Positive control: logs/2026-12-15/20261215_034100/dev-loop/events.jsonl line 62 contains dev-loop.wait.over_budget for wait game-dll-build:2026-12-15T03:44:19.986Z (issue-d26c5dd08d8e).
- Retained logs/2026-12-15 run directories are 32 entries starting with 20261215_011315_lab-human; there is no 03:11/03:12 dev-loop directory for this wait.
- The issue record and .dev/agent-wake/events.jsonl (wake.queued 2026-12-15T03:12:13.866Z for wake-ec1f08d7a4c1) corroborate the occurrence, but the journal half of proof_expectation is missing. Same defect as tracked here.

## Review (occurrences-appended)

### 2026-12-15T09:06:52.718Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-72182eab47b2, wait game-dll-build:2026-12-15T03:24:06.028Z, issue created 2026-12-15T03:25:06.744Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned all 116 events*.jsonl files under logs/, 0 hits for either id.
- logs/2026-12-15 has 32 run dirs starting 20261215_011315_lab-human and 20261215_014744; there is no run dir around 03:24-03:25 (first near that time is 20261215_034100). Positive control: logs/2026-12-15/20261215_034100/dev-loop/events.jsonl line 62 has dev-loop.wait.over_budget for later wait game-dll-build:2026-12-15T03:44:19.986Z (issue-d26c5dd08d8e).
- The issue record exists (coord.issue.opened 03:25:06.745Z) and .dev/agent-wake/events.jsonl has wake.queued 03:25:07.573Z, so the missing half is the dev-loop runtime wait journal record required by proof_expectation.

## Review (occurrences-appended)

### 2026-12-15T09:15:36.576Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-1efc3d386678, wait game-dll-build:2026-12-15T03:32:01.155Z, issue created 2026-12-15T03:33:02.329Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned all 117 events*.jsonl files under logs/, 0 hits for either id.
- logs/2026-12-15 has 32 run dirs starting 20261215_011315_lab-human; no run dir around 03:32-03:33 (nearest before/after: 20261215_021708 and 20261215_034100). Positive control: logs/2026-12-15/20261215_034100/dev-loop/events.jsonl line 62 has dev-loop.wait.over_budget for later wait game-dll-build:2026-12-15T03:44:19.986Z (issue-d26c5dd08d8e).
- The issue record exists (coord.issue.opened 03:33:02.329Z) and .dev/agent-wake/events.jsonl has wake.queued 03:33:03.374Z, so the missing half is the dev-loop runtime wait journal record required by proof_expectation.

## Review (occurrences-appended)

### 2026-12-15T09:19:25.514Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for missing dev-loop wait journal events (issue-4611062ade7b, wait exe-build:17:2026-12-15T03:39:40.070Z, issue created 2026-12-15T03:40:40.833Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal: scanned all events*.jsonl files under logs/, 0 hits for either id.
- At trigger time the runtime manifest was logs/2026-12-14/20261214_192338/run.json; that directory contains only run.json and server-01/ (no dev-loop/ directory). .dev/dev-loop-console.log printed "unable to record launch evidence: [Errno 2] No such file or directory: ...\2026-12-14\20261214_192338\dev-loop\events.jsonl" during the same build window (678 such lines total in the console log); devscripts/dev-loop.py record_runtime_event catches OSError and only prints.
- Earliest retained dev-loop journal logs/2026-12-15/20261215_034100/dev-loop/events.jsonl starts at 03:41:00, after the 03:40:40 wait. Positive control: same journal line 62 has dev-loop.wait.over_budget for later wait game-dll-build:2026-12-15T03:44:19.986Z (issue-d26c5dd08d8e).
- The issue record exists (coord.issue.opened 03:40:40.833Z) and .dev/agent-wake/events.jsonl has wake.queued 03:40:41.856Z (wake-e0d5c978394e), so the missing half is the dev-loop runtime wait journal record required by proof_expectation.

## Review (non-recurrence-evidence)

### 2026-12-15T09:50:12.308Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Non-recurrence evidence for missing dev-loop wait journal events (issue-207ff3ffbf83, wait exe-build:74:2026-12-15T06:19:37.865Z, issue created 2026-12-15T06:20:38.962Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- Both wait journal records are present this time in logs/2026-12-15/20261215_044935/dev-loop/events.jsonl: line 301 dev-loop.wait.reviewer-wake 2026-12-15T06:20:43.637Z (wait_id exe-build:74:2026-12-15T06:19:37.865Z, issue issue-207ff3ffbf83, wake queued true adapter codex launch_error empty) and line 302 dev-loop.wait.over_budget 2026-12-15T06:20:43.640Z (same wait_id, issue, created true).
- At trigger time the retained runtime manifest logs/2026-12-15/20261215_044935/run.json existed; the run's dev-loop/events.jsonl contains 306+ lines including control events lines 299-300 and build completion line 306. The run and dev-loop journal covered the wait window, so the journal half of proof_expectation exists for this occurrence.
- Missing-event defect tracked here did not reproduce for issue-207ff3ffbf83 / wake-f0d5243378eb. Earlier occurrences with no retained wait journal record remain as documented above.

## Agent suggestion

### 2026-12-15T09:57:11.209Z — build-wait-reviewer

Non-recurrence evidence (build-wait-reviewer wake-4387cc2ca064, issue-6477930842b8, wait game-dll-build:2026-12-15T07:39:21.059Z): both dev-loop.wait events exist at logs/2026-12-15/20261215_073410/dev-loop/events.jsonl lines 131-132: dev-loop.wait.reviewer-wake 07:40:24.019Z (wait_id/issue match, queued=true, adapter codex, launch deferred) and dev-loop.wait.over_budget 07:40:24.019Z (created=true, exact wait record). Journal half of proof_expectation present for this occurrence.

## Agent suggestion

### 2026-12-16T02:54:09.579Z — build-wait-reviewer

Non-recurrence evidence (build-wait-reviewer wake-e25abc34b816, issue-49896f4102c8, wait game-dll-build:2026-12-15T15:57:19.166Z): both wait journal records exist in logs/2026-12-15/20261215_154921/dev-loop/events.jsonl: line 185 dev-loop.wait.reviewer-wake 2026-12-15T15:58:21.248Z (wait_id/issue match, queued=true, adapter codex, launch deferred) and line 186 dev-loop.wait.over_budget 2026-12-15T15:58:21.248Z (same wait_id, issue, created=true, exact wait record). The run and dev-loop journal cover the wait window, so the missing-journal defect tracked here did not recur for this occurrence.

## Agent suggestion

### 2026-12-20T15:06:15.042Z — editor-scroll

Observed 2026-12-20 UTC: watcher repeatedly cannot append to the missing run dev-loop journal parent for 20261220_055709. .dev/dev-loop-watch.log reached 1,429,083,803 bytes and console log 421 MB. Build request accepted but remained queued; human client state was preserved. Restored the missing journal directory only; history remains unavailable. Add bounded logging and ensure journal parent creation on append.
