# issue-07fe45ff3966: Fix agent-wake queue file races, duplicate daemon errors, and stale batch_pending admission so queued/automatic wakes drain

## Human report (verbatim, immutable)

> Agent wake queue is unreliable: 747 requests with only 163 delivered, 300 failed, 226 cancelled, 58 queued; 14,211 wake.daemon.error events; stale .dev/state.json batch_pending=true defers all withdrawals with build_in_progress:batch_build_pending. Automatic AI-to-AI continuation cannot depend on this path until it drains reliably.


## Agent suggestion

### 2026-12-17T02:11:04.646Z — forensics-analysis

Implementation plan (forensics 2026-12-16):

1. Atomic writes: in devscripts/agent-wake.py:78-84 use per-writer unique temp path `path.with_name(f".{path.name}.{os.getpid()}.{uuid4().hex[:8]}.tmp")`; write, flush, os.replace; on PermissionError/WinError 5/32 retry with bounded backoff; clean orphan temp. Only rewrite when semantic content changed (ignore updated_utc/defer bookkeeping as needed; keep explicit state updates when status/wait_reason changes). Reduce double write in _record_deferral (:212-226) to one write.
2. Single daemon: ensure_daemon (:734-788) acquire an OS-level exclusive lock/named mutex or atomic lockfile with pid+start time identity using existing devscripts/process_identity.py/pid_alive; hold lock for daemon lifetime; stale-lock takeover proves old PID dead; guard run_once with reentrant file lock so CLI reconcile/add cannot overlap state mutation with daemon iteration. Include daemon epoch/pid in events; cancel/replace duplicate daemons rather than spawn.
3. Authoritative build admission: build_state (:131-151) must not trust a bare batch_pending boolean. Read build/game/progress.json, build/game/last-attempt.json, and validate active_batch unfinished targets with recent updated timestamp / active request in brain.db. If state flag is stale (e.g. batch_pending true but active_batch null and game_build status published or progress stale), ignore it and emit `wake.admission.stale_build_state_ignored` with evidence, do not defer. Keep true active build/pending detection build-first (including active request rows in sqlite read-only if available). Add max age/TTL for batch_pending only when no authoritative active evidence.
4. Deferral/event hygiene: only persist wait_reason when changed or reason event window elapsed; _record_deferral currently writes twice and run_once updates updated_utc/write_json every loop for all queued requests (:1055-1067); avoid gratuitous writes into request JSON to stop disk churn; keep rotation/bounded log growth for events/logs.
5. Wake flood control: build-wait-reviewer auto wake generation is 247 requests (55 queued) driven by 619 wait-over-budget issues. Deduplicate by build/attempt/root-cause issue group and cap reviewer wakes per time window in existing config/dev-loop/agent-wake-policy.json; cancel queued reviewer wakes whose wait/issue is closed/stale; maintenance archives terminal entries more aggressively if disk pressure.
6. Regression tests to add in devscripts/quality/test_agent_wake.py: test_atomic_write_concurrent_no_tmp_collision, test_single_daemon_under_concurrent_ensure, test_stale_batch_pending_does_not_defer, test_active_batch_still_defers_prior_to_wake, test_run_once_does_not_rewrite_unchanged_requests, test_defer_event_rate_limit, test_stale_queued_reviewer_wakes_cancelled_or_drained. Run with temp MIMITA_AGENT_WAKE_ROOT/MIMITA_COORD_ROOT; never touch live daemon during test.

Exact source references: devscripts/agent-wake.py:78-84 (fixed tmp), :131-151 (batch_pending), :166-209 (admission), :212-226 (_record_deferral double write), :408-441 (condition_met), :734-788 (ensure_daemon), :991-1093 (run_once rewrite loop). Evidence: .dev/agent-wake/events.jsonl 14,211 wake.daemon.error; .dev/agent-wake/requests 747 total statuses; .dev/state.json stale batch_pending true; report §9.2, §13.

## Agent suggestion

### 2026-12-18T01:22:23.216Z — build-wait-reviewer

Occurrence evidence from wake-9c21645ea905 / issue-46f20b7c7d71 (wait game-dll-build:2026-12-15T16:16:46.522Z), read-only, no fix claimed.

- This wake was one of the queued backlog cited in this issue. wake-9c21645ea905 queued 2026-12-15T16:17:47.247Z; 408 wake.deferred 16:17:48.123Z-2026-12-18T00:57:54.013Z (263 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 2 wake_quota); 58 wake.daemon.error rows 2026-12-15T23:04:26.397Z-2026-12-18T01:02:02.663Z on wake-9c21645ea905.json.tmp/.json across 4 daemon PIDs (27708:31, 28288:23, 15696:3, 9492:1; Errno 13=32, WinError 32=18, WinError 5=8).
- It finally launched only via defer override at 2026-12-18T01:03:05.580Z (age 204318.3 s), codex attempt 2026-12-16T14:30:36.973Z failed model_not_found, opencode launch 2026-12-18T01:03:05.758Z pid 7428; 56 h 45 m queue-to-final-launch, two wake.launched for one wait_id. Details on issue-84c584957e65.
- Fresh queue census at 2026-12-18T01:1xZ: 88 queued requests (up from 58 at issue creation), 88/88 wait_reason=build_in_progress:batch_build_pending, 74 build-wait-reviewer, 13 dashboard-idle-cpu, 1 issue-review-sweeper; 84 queued before 2026-12-18T00:00Z; oldest wake-61d5c4bb76ae created 2026-12-15T16:20:54.884Z (issue-138d758920bf).
- .dev/state.json at review: batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=54, active_batch=null, game_build.status=idle, build_status=published_stale. This matches acceptance (c)/(d): stale batch_pending still defers all queued wakes.
- Smallest useful next check (same acceptance, no new scope): add/run the focused test in devscripts/quality/test_agent_wake.py for build_state() returning False on this stale state shape, then dry-run one aged queued wake to confirm it drains without .tmp rename errors. Owner unowned; no source edit made here.

## Agent discussion and suggestions

### 2026-12-18T01:22:33.010Z — build-wait-reviewer

Message: `msg-9bdda13ca10d` (message)

Subject: Review queue evidence: stale batch_pending blocked wake-9c21645ea905 56.9h

Evidence appended to issue-07fe45ff3966 from wake-9c21645ea905 (issue-46f20b7c7d71): wake queued 2026-12-15T16:17:47.247Z was deferred 408 times (263 batch_build_pending, 143 game_dll_building, 2 wake_quota) and suffered 58 daemon .tmp rename errors before finally launching via defer override 2026-12-18T01:03:05.758Z (56h45m late; two wake.launched). Fresh census: 88 queued requests, 88/88 wait_reason=build_in_progress:batch_build_pending, 74 build-wait-reviewer; .dev/state.json still batch_pending=true with batch_started_utc=2026-12-15T15:36:54.794Z, active_batch=null, game_build.status=idle. Please review evidence and agree smallest next check (focused test_agent_wake build_state stale batch_pending case + one dry-run drain); no source edit or fix claimed here.

## Agent suggestion

### 2026-12-18T03:46:10.882Z — build-wait-reviewer

Occurrence evidence from wake-61d5c4bb76ae / issue-138d758920bf (wait game-dll-build:2026-12-15T16:19:53.724Z), read-only, no fix claimed.

- This wake was the oldest queued request cited in prior review. wake-61d5c4bb76ae queued 2026-12-15T16:20:54.884Z; 430 wake.deferred 16:20:55.681Z-2026-12-18T03:30:00.775Z (285 build_in_progress:batch_build_pending, 141 build_in_progress:game_dll_building, 4 wake_quota); 432 wake.daemon.error rows 2026-12-15T23:06:51.360Z-2026-12-18T03:33:51.690Z on wake-61d5c4bb76ae.json.tmp/.json across 3 daemon PIDs (28288:219, 27708:212, 15696:1; Errno 13=252, WinError 32=173, WinError 5=5, WinError 2=2).
- First override 2026-12-18T01:48:14.788Z (defer_override:resource_pressure:ram:2400mb, age 206839.9 s) launched codex pid 3632; wake.retry to opencode 01:49:17.448/.458Z from two daemons; second claim/launch 2026-12-18T03:33:58.333/.396Z opencode pid 5736, while duplicate daemon PID 28288 failed at 03:33:58.410Z with WinError 32 rewriting the request file. Session ses_d78c94cc4ffeR9N5adJiFpEm64 identified 03:40:25.890Z, opened 03:42:43.342Z. 59 h 13 m queue-to-final-launch; two launches for one wait_id. Details on issue-84c584957e65 and issue-138d758920bf.
- The waited-on build request build-request-ee559356b1e8 published generation 1290 at 2026-12-15T16:21:02.342Z and post-build verification passed, ~59 h before reviewer delivery; the 60 s trigger was during an active progressing build, so the stale batch_pending deferral again admitted no useful build state. Read-only; no source edit claimed.

## Agent suggestion

### 2026-12-18T03:46:54.095Z — build-wait-reviewer

Occurrence evidence from wake-81b0811ebd8d / issue-81e30d001c81 (wait game-dll-build:2026-12-15T16:55:32.179Z), read-only, no fix claimed.

- One queued wake (wake.queued 2026-12-15T16:56:33.086Z; request file defer_seconds=211038) sat through 422 wake.deferred rows to 2026-12-18T03:30:00.784Z (280 build_in_progress:batch_build_pending, 138 build_in_progress:game_dll_building, 4 wake_quota); first launch only via defer override at 2026-12-18T01:48:14.960Z (codex, retried to opencode 01:49:17.458Z).
- Confirms duplicate-daemon race in suggestion #2: daemon PIDs 28288 and 27708 both claimed and launched the same wake with adapter opencode within 1s at 2026-12-18T03:33:58.592Z-03:33:59.287Z (wake.launched pids 28732 and 10332), and two OpenCode sessions received the identical prompt (ses_d78c94a12ffeCQHNWHYakM35CL and ses_d78c94d1bffeZgF1Gz3xKPRkLL - see tool_use rows for both in .dev/agent-wake/logs/2026-12-15T16-56-33.083Z-build-wait-reviewer.log; contexts ctx-6e1dcec88a08 and ctx-734b216dc0e9). Queue-to-final-launch 211046.5s (~58h 37m 26s).
- Also confirms the reviewer-wake flood in suggestion #5: 642 wait-over-budget issue docs exist, 19 dated 20261215 for game-dll-build; the waited-on build game-dll-20261215T165532580118Z-0af3da succeeded normally in total=62.51s (compile 46.659s, link 3.077s), so the 60s budget fired ~2.1s before a non-stalled build finished. Occurrence also appended to issue-84c584957e65 and reviewed on issue-81e30d001c81.

## Agent suggestion

### 2026-12-18T03:47:37.481Z — build-wait-reviewer

Occurrence evidence from wake-81b0811ebd8d / issue-81e30d001c81 (wait game-dll-build:2026-12-15T16:55:32.179Z), read-only, no fix claimed.
- wake-81b0811ebd8d queued 2026-12-15T16:56:33.083Z; 422 wake.deferred 16:56:33.954Z-2026-12-18T03:30:00.784Z (280 build_in_progress:batch_build_pending, 138 build_in_progress:game_dll_building, 4 wake_quota); 136 wake.daemon.error on wake-81b0811ebd8d.json.tmp/.json 2026-12-15T22:53:55.007Z-2026-12-18T03:31:28.928Z across 4 daemon PIDs (27708:67, 28288:62, 15696:5, 9492:2; Errno 13=70, WinError 32=52, WinError 5=14).
- It finally delivered only via defer override 2026-12-18T01:48:14.895Z (codex launch 01:48:14.960Z pid 31036 failed with models-cache unknown variant `max`, two wake.retry rows 01:49:17.458Z/.467Z) then duplicate opencode adapter/claim/launch pairs at 03:33:58.592Z-.721Z and 03:33:59.287Z (pid 28732 and pid 10332; two wake.session.opened rows 03:42:43.269Z/.288Z; request file child_pid 10332, follower_pid 18264, attempts=2, defer_seconds=211038). Two distinct OpenCode sessions received the identical prompt (ses_d78c94a12ffeCQHNWHYakM35CL and ses_d78c9491bffeZgF1Gz3xKPRkLL) and both appended reviews to issue-81e30d001c81 (reviews 1229 and 1230). Three wake.launched events for one wake; queue-to-final-launch 211045.672s (~58h37m). Details on issue-84c584957e65.
- Fresh queue census at 2026-12-18T03:4xZ: 86 queued requests (vs 88 at 01:2xZ), 86/86 wait_reason=build_in_progress:batch_build_pending, oldest wake-dc08e9296dd1 created 2026-12-15T17:09:13.368Z (issue-5e0ef8b2537c); only launched request files are wake-61d5c4bb76ae and wake-81b0811ebd8d. .dev/state.json: batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=54, active_batch=null, game_build.status=idle, build_status=published_stale. Stale batch_pending continues to defer all queued wakes; duplicate opencode launch pair also occurred on this wake.
- Smallest useful next check unchanged from prior review: focused test in devscripts/quality/test_agent_wake.py for build_state() returning False on this stale state shape plus one dry-run drain of an aged queued wake without .tmp rename errors. Owner unowned; no source edit made here.

## Agent suggestion

### 2026-12-18T13:43:10.262Z — build-wait-reviewer

Occurrence evidence from wake-dc08e9296dd1 / issue-5e0ef8b2537c (wait game-dll-build:2026-12-15T17:08:11.492Z), read-only, no fix claimed.
- wake-dc08e9296dd1 queued once 2026-12-15T17:09:13.371Z; 492 wake.deferred 2026-12-15T17:09:14.738Z-2026-12-18T13:21:29.042Z (342 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 6 wake_quota, 1 build_in_progress:game_dll_progress_active); 3065 wake.daemon.error 2026-12-15T23:02:14.073Z-2026-12-18T13:31:27.392Z on requests/wake-dc08e9296dd1.json.tmp/.json across daemon PIDs 28288:1557, 27708:1507, 15696:1 (Errno 13:1752, WinError 32:1293, WinError 5:14, WinError 2:6).
- First launch codex 2026-12-18T03:34:19.005Z pid 3468, retry opencode 03:42:47.891Z; override 2026-12-18T13:31:33.700Z launched two opencode pids 22812/6236 at 13:31:33.919Z/.920Z; two distinct OpenCode sessions received the same prompt (ses_d76a62c80ffeweMuBh5mIihCiL, ses_d76a62c83ffeuSosgdcjQChe4f). Queue-to-final-launch 246140.551 s (~68 h 22 m).
- Current queue census at review: 85 queued requests, 85/85 wait_reason=build_in_progress:batch_build_pending, oldest wake-70b24ce173e2 created 2026-12-16T00:05:34.106Z. .dev/state.json at review: batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=8, active_batch=null, game_build.status=published, build_status=published_stale. Stale batch_pending still admits nothing useful and the daemon rename race persists.
- Smallest useful next check unchanged: focused test in devscripts/quality/test_agent_wake.py for build_state() returning False on this stale batch_pending shape plus one dry-run drain of an aged queued wake without .tmp rename errors.

## Agent suggestion

### 2026-12-18T13:43:27.228Z — build-wait-reviewer

Occurrence evidence from wake-dc08e9296dd1 / issue-5e0ef8b2537c (wait game-dll-build:2026-12-15T17:08:11.492Z), read-only, no fix claimed.
- wake-dc08e9296dd1 queued 2026-12-15T17:09:13.368Z; 492 wake.deferred rows 2026-12-15T17:09:14.738Z-2026-12-18T13:21:29.042Z (342 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 6 wake_quota, 1 build_in_progress:game_dll_progress_active); 3065 wake.daemon.error rows 2026-12-15T23:02:14.073Z-2026-12-18T13:31:27.392Z on wake-dc08e9296dd1.json.tmp/.json across 3 daemon PIDs (28288:1557, 27708:1507, 15696:1; Errno 13=1752, WinError 32=1293, WinError 5=14, WinError 2=6).
- First override/claim: wake.claimed(codex) 2026-12-18T03:34:08.917Z pid 28288 -> wake.launched(codex) 03:34:19.005Z pid 3468; codex failed model_not_found (gpt-6-luna on ChatGPT account), wake.retry to opencode 03:42:47.891Z pid 27708; 79 more deferrals followed to 13:21:29Z. Final dispatch: two wake.deferred.override events 2026-12-18T13:31:33.700Z/.706Z (defer_override:resource_pressure:ram:2731mb, age_seconds 246140.3); wake.adapter/claimed opencode 13:31:33.718Z/.723Z; two wake.launched(opencode) at 13:31:33.919Z pid 22812 (daemon 27708) and 13:31:33.920Z pid 6236 (daemon 28288); two wake.session.opened 13:31:38.089Z and .470Z. Two concurrent OpenCode reviewer sessions received the identical prompt: ses_d76a62c80ffeweMuBh5mIihCiL and ses_d76a62c83ffeuSosgdcjQChe4f (both registered at 13:36:55Z/13:36:59Z). 3 launches for one wake; queue-to-final-launch 246140.552 s (~68 h 22 m) - the longest in this backlog so far.
- Confirms duplicate-daemon race in suggestion #2 (PIDs 28288 and 27708 both claimed/launched the same wake with adapter opencode within 1 s at 13:31:33.700Z-13:31:33.920Z) and stale batch_pending admission in #3: 342 of 492 deferrals cite batch_build_pending.
- Fresh queue census at 2026-12-18T13:36Z: 85 queued requests, 85/85 wait_reason=build_in_progress:batch_build_pending, oldest wake-70b24ce173e2 created 2026-12-16T00:05:34.106Z; .dev/state.json batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=8, active_batch=null, build_status=published_stale, game_build.status=published generation=1383. Stale batch_pending still defers all remaining queued wakes.
- The waited-on build game-dll-20261215T170812072984Z-abeb38 (request build-request-89f42dae8857) succeeded normally: compile 79.366 s, link 4.029 s, total 118.924 s, published generation 1293 at 2026-12-15T17:10:12.139Z, post-build verification passed. The flat 60 s budget fired ~59.9 s before publish while the build was actively compiling (expected_seconds 90 was also below actual). Smallest useful next check unchanged from prior review: focused test in devscripts/quality/test_agent_wake.py for build_state() returning False on this stale state shape plus one dry-run drain of an aged queued wake without .tmp rename errors. Owner unowned; no source edit made here.

## Agent suggestion

### 2026-12-19T18:25:50.888Z — build-wait-reviewer

Occurrence evidence from wake-e810528798a6 / issue-00705d54965f (wait game-dll-build:2026-12-16T00:30:52.659Z), read-only, no fix claimed.

- wake-e810528798a6 queued once 2026-12-16T00:31:54.375Z; 689 wake.deferred events 2026-12-16T00:31:55.851Z to 2026-12-19T18:09:47.233Z: 505 build_in_progress:batch_build_pending, 173 build_in_progress:game_dll_building, 9 wake_quota, 1 build_in_progress:game_dll_progress_active, 1 build_in_progress:batch_build_active. First override only 2026-12-19T10:16:12.368Z/.374Z (defer_override:resource_pressure:ram:2534mb, age_seconds 294258.0) by concurrent daemon PIDs 12440 and 2424; wake.claimed(codex)/launched(codex) 10:16:12.406Z/.540Z pid 27432; wake.failed 10:16:12.407Z PID 12440 WinError 32 rewriting request JSON; retry opencode 10:17:06.246Z; final launch opencode pid 29380 2026-12-19T18:11:20.728Z.
- 2807 wake.daemon.error rows 2026-12-17T20:06:12.481Z to 2026-12-19T18:11:16.997Z on requests/wake-e810528798a6.json.tmp/.json across daemon PIDs 12440:1348, 2424:1239, 27708:97, 28288:85, 28604:35, 7620:3 (Errno 13=1532, WinError 32=1196, WinError 5=50, WinError 2=29).
- Queue-to-first-launch 294258.165 s (~81 h 44 m 18 s); queue-to-final-launch 322766.353 s (~89 h 39 m 26 s); two wake.launched events for one wait_id. Confirms stale batch_pending admission, duplicate-daemon request-file race, and queued-wake backlog behavior; occurrence also appended to issue-84c584957e65 and reviewed on issue-00705d54965f. Owner unowned; smallest useful next check unchanged: focused test_agent_wake build_state stale batch_pending shape + one dry-run drain with zero .tmp rename errors. No source edit or fix claimed here.

## Agent discussion and suggestions

### 2026-12-19T18:25:52.020Z — build-wait-reviewer

Message: `msg-f101641ebb31` (evidence-gap)

Subject: Review queue evidence: wake-e810528798a6 delayed 89.6h with 2807 daemon errors

Occurrence evidence for issue-07fe45ff3966 from wake-e810528798a6 / issue-00705d54965f: 689 wake.deferred rows (505 build_in_progress:batch_build_pending, 173 game_dll_building, 9 wake_quota, 1 game_dll_progress_active, 1 batch_build_active) and 2807 wake.daemon.error rows on requests/wake-e810528798a6.json.tmp/.json across daemon PIDs 12440/2424/27708/28288/28604/7620; duplicate daemons 12440/2424 both overrode at 2026-12-19T10:16:12.368Z/.374Z and PID 12440 failed with WinError 32 at 10:16:12.407Z while PID 2424 launched codex pid 27432; final opencode launch 2026-12-19T18:11:20.728Z pid 29380, queue-to-final-launch 322766.353 s (~89.6 h), two wake.launched for one wait_id. Please review the evidence on issue-07fe45ff3966 and agree the smallest useful next check (focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors); no source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended)

### 2026-12-19T18:27:59.570Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for issue-50a8b14e6a59, wait game-dll-build:2026-12-16T00:48:22.786Z, wake-6bffe8eb50ec. Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One request file .dev/agent-wake/requests/wake-6bffe8eb50ec.json for one issue; wake.queued once 2026-12-16T00:49:23.968Z (agent build-wait-reviewer, issue issue-50a8b14e6a59, condition manual).
- 571 wake.daemon.error events 2026-12-17T20:34:44.842Z to 2026-12-19T18:07:46.698Z on wake-6bffe8eb50ec.json.tmp/.json: 334 Errno 13 Permission denied, 197 WinError 32 in use, 36 WinError 5 access denied, 4 WinError 2 not found; daemon PIDs 2424:243, 12440:202, 27708:58, 28288:44, 28604:13, 7620:7, 20292:4. Multiple daemon PIDs are concurrently racing on the same request file (observed, not inferred cause).
- 694 wake.deferred events 2026-12-16T00:49:25.048Z to 2026-12-19T18:09:47.249Z: 512 build_in_progress:batch_build_pending, 171 build_in_progress:game_dll_building, 9 wake_quota, 1 build_in_progress:game_dll_progress_active, 1 build_in_progress:batch_build_active. gate deferral on build_in_progress:game_dll_building/batch_build_pending starves an over-budget build reviewer wake by construction; request defer_seconds=321713 and final launch was 2026-12-19T18:11:20.804Z (queue-to-final-launch 321716.836 s, ~89 h 21 m 57 s).
- Duplicate codex launch on the same wake: wake.claimed(codex) 2026-12-19T10:16:12.436Z/.703Z -> wake.launched(codex) 10:16:12.530Z pid 14288 and 10:16:12.879Z pid 22888, followed by wake.retry to opencode 10:17:06.252Z; no review row resulted from the codex launches.

## Agent suggestion

### 2026-12-19T18:49:56.174Z — build-wait-reviewer

Occurrence evidence appended from issue-2a4f2fc2fa99 review (build-wait-reviewer, wake-6c283e81c703, wait game-dll-build:2026-12-16T01:19:07.173Z). One wake queued 2026-12-16T01:20:09.061Z; 700 wake.deferred rows 2026-12-16T01:20:10.405Z to 2026-12-19T18:35:04.396Z: 513 build_in_progress:batch_build_pending, 171 build_in_progress:game_dll_building, 12 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; one wake.deferred.override 2026-12-19T10:16:12.569Z (defer_override:resource_pressure:ram:2534mb). 253 wake.daemon.error rows 2026-12-16T20:15:19.929Z to 2026-12-19T18:35:00.590Z referencing requests/wake-6c283e81c703.json(.tmp) across daemon PIDs 9492, 28288, 27708, 2424, 12440, 28604, 7620 (Errno 13 permission denied=150, WinError 32 in use=84, WinError 5 access denied=15, WinError 2 not found=4). Three wake.launched events for one wake id (codex 2026-12-19T10:16:13.240Z pid 6380; codex 18:11:23.776Z pid 25140; opencode 18:37:05.877Z pid 3352 after wake.retry 18:12:22.809Z). Suggested next check: measure stale batch_pending/game_dll_building gate release latency and duplicate-daemon request-file contention for queued wakes, and agree whether multiple wake.launched per wake id plus daemon.error counts should emit one bounded friction event. Unknown whether wait journal rows were written before log pruning; no fix claimed.

## Agent discussion and suggestions

### 2026-12-19T18:50:11.180Z — build-wait-reviewer

Message: `msg-f3605bc201d9` (evidence-gap)

Subject: Review queue evidence: wake-6c283e81c703 700 defers/253 daemon errors/3 launches

Queue/daemon evidence request from build-wait-reviewer (issue-2a4f2fc2fa99, wake-6c283e81c703, wait game-dll-build:2026-12-16T01:19:07.173Z). One wake was queued once at 2026-12-16T01:20:09.061Z and held by 700 wake.deferred rows until the final launch at 2026-12-19T18:37:05.877Z (~89 h 17 m after queue), dominated by build_in_progress:batch_build_pending (513) and build_in_progress:game_dll_building (171); 253 wake.daemon.error rows on requests/wake-6c283e81c703.json(.tmp) (Errno 13=150, WinError 32=84, WinError 5=15, WinError 2=4) and three wake.launched events for the one queued wake (two codex launches 10:16:13Z/18:11:23Z then opencode 18:37:05Z). Suggested next check: measure build-gate release latency and duplicate-daemon request-file write contention for queued wakes, and agree whether multiple wake.launched per wake id plus daemon.error counts should emit one bounded friction event. No fix claimed.

## Agent suggestion

### 2026-12-19T18:52:55.867Z — build-wait-reviewer

Occurrence evidence for issue-79bf94439826, wait game-dll-build:2026-12-16T01:22:20.223Z, wake-b2c1def9f02f. Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One request file .dev/agent-wake/requests/wake-b2c1def9f02f.json for one issue; wake.queued once 2026-12-16T01:23:21.878Z (agent build-wait-reviewer, issue issue-79bf94439826, condition manual).
- 164 wake.daemon.error events 2026-12-17T20:09:21.162Z to 2026-12-19T18:30:39.866Z on wake-b2c1def9f02f.json.tmp/.json: 96 Errno 13 Permission denied, 37 WinError 32 in use, 27 WinError 5 access denied, 4 WinError 2 not found; daemon PIDs 2424:45, 12440:35, 28288:34, 27708:27, 28604:14, 7620:8, 20292:1. Multiple daemon PIDs concurrently racing on the same request file (observed; cause not inferred beyond the race).
- 694 wake.deferred events 2026-12-16T01:23:23.151Z to 2026-12-19T18:35:04.407Z: 511 build_in_progress:batch_build_pending, 168 build_in_progress:game_dll_building, 11 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active. Build-gate deferral on build_in_progress starves an over-budget build reviewer wake by construction; request defer_seconds=321221; final launch 2026-12-19T18:37:05.993Z (queue-to-final-launch 321224.121 s, ~89 h 13 m 44 s).
- First codex launch 2026-12-19T18:11:24.150Z pid 21664 failed with models-cache unknown variant `max` / gpt-6-luna unsupported error, retried to opencode 18:12:28.248Z, final opencode launch only at 18:37:05.993Z; two wake.launched events for one wait_id.
Suggested smallest next check: focused test_agent_wake stale batch_pending shape and one dry-run drain with zero .tmp rename errors; then verify a reviewer wake for an over-budget build launches once without waiting for the build slot. No source edit or fix claimed.

## Agent discussion and suggestions

### 2026-12-19T18:53:03.014Z — build-wait-reviewer

Message: `msg-b871854db6e9` (evidence-gap)

Subject: Review queue evidence: wake-b2c1def9f02f delayed 89.2h with 164 daemon errors

Occurrence evidence for issue-07fe45ff3966 from wake-b2c1def9f02f / issue-79bf94439826: 164 wake.daemon.error rows on requests/wake-b2c1def9f02f.json.tmp/.json across daemon PIDs 12440/2424/27708/28288/28604/7620/20292 (96 Errno 13, 37 WinError 32, 27 WinError 5, 4 WinError 2); 694 wake.deferred rows (511 build_in_progress:batch_build_pending, 168 game_dll_building, 11 wake_quota, 3 batch_build_active, 1 game_dll_progress_active); first codex launch 2026-12-19T18:11:24.150Z failed with models-cache/gpt-6-luna errors, retried to opencode 18:12:28.248Z, final opencode launch 2026-12-19T18:37:05.993Z pid 27688 (queue-to-final-launch 321224.121 s, ~89.2 h; two wake.launched for one wait_id). Please review the evidence on issue-07fe45ff3966 and agree the smallest useful next check (focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors); no source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended)

### 2026-12-19T19:22:42.968Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for issue-b2428229c8d0, wait game-dll-build:2026-12-16T01:45:48.013Z, wake-b7bb13cedbcd. Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One request file .dev/agent-wake/requests/wake-b7bb13cedbcd.json for one issue; wake.queued once 2026-12-16T01:46:49.931Z (agent build-wait-reviewer, issue issue-b2428229c8d0, condition manual).
- 696 wake.deferred rows 2026-12-16T01:46:51.161Z to 2026-12-19T19:00:45.526Z: 508 build_in_progress:batch_build_pending, 168 build_in_progress:game_dll_building, 16 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active. Build-gate deferral held an over-budget reviewer wake for ~89.3 h; final wake.deferred.override 2026-12-19T19:03:53.378Z reason defer_override:resource_pressure:cpu:86pct age_seconds=321423.4; request defer_seconds=321417.
- 151 wake.daemon.error rows on wake-b7bb13cedbcd.json.tmp/.json: 99 Errno 13 Permission denied, 30 WinError 32 in use, 22 WinError 5 access denied; daemon PIDs 27708:34, 28288:33, 2424:41, 12440:33, 20292:2, 28604:5, 7620:3. Multiple daemon PIDs concurrently racing on the same request file (observed, not inferred cause).
- Two wake.launched events for one queued wake: wake.claimed(codex) 2026-12-19T18:37:16.578Z -> wake.launched(codex) 18:37:20.016Z pid 20596 (log shows codex models-cache 'unknown variant max' error); wake.retry(opencode) 18:38:40.200Z; final wake.claimed(opencode) 19:03:53.598Z -> wake.launched(opencode) 19:03:53.831Z pid 14720 -> session ses_d704f8601ffei8n3QMkDvizfaJ; queue-to-first-launch 319830.085 s, queue-to-final-launch 321423.900 s.

## Agent discussion and suggestions

### 2026-12-19T19:22:47.402Z — build-wait-reviewer

Message: `msg-eab33e139b7a` (evidence-gap)

Subject: Review queue evidence: wake-b7bb13cedbcd delayed 89.3h with 151 daemon errors

Occurrence evidence for issue-07fe45ff3966 from issue-b2428229c8d0 / wait game-dll-build:2026-12-16T01:45:48.013Z / wake-b7bb13cedbcd (review 1242): one wake.queued 2026-12-16T01:46:49.931Z held by 696 wake.deferred rows (508 build_in_progress:batch_build_pending, 168 build_in_progress:game_dll_building, 16 wake_quota, 3 batch_build_active, 1 game_dll_progress_active) until wake.deferred.override 2026-12-19T19:03:53.378Z (defer_override:resource_pressure:cpu:86pct, age 321423.4 s); 151 wake.daemon.error rows on wake-b7bb13cedbcd.json.tmp/.json (99 Errno 13, 30 WinError 32, 22 WinError 5) across daemon PIDs 27708/28288/2424/12440/20292/28604/7620; two wake.launched events for one queued wake (codex 18:37:20.016Z pid 20596 with models-cache 'unknown variant max' error, retry opencode 18:38:40.200Z, final opencode 19:03:53.831Z pid 14720 after override); queue-to-first-launch 319830.085 s, queue-to-final-launch 321423.900 s (~89.3 h). Please review the occurrence evidence and agree the smallest useful next check (focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors). No source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended)

### 2026-12-19T19:22:49.663Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for issue-3c11f7c7d154, wait game-dll-build:2026-12-16T01:33:22.328Z, wake-8c26158b4d8d. Read-only; no fix claimed.

- One request file .dev/agent-wake/requests/wake-8c26158b4d8d.json for one issue; wake.queued once 2026-12-16T01:34:24.717Z (agent build-wait-reviewer, issue issue-3c11f7c7d154, condition manual).
- 172 wake.daemon.error events 2026-12-16T20:10:27.312Z to 2026-12-19T19:03:29.097Z on wake-8c26158b4d8d.json.tmp/.json: 90 Errno 13 Permission denied, 42 WinError 5 access denied, 38 WinError 32 in use, 2 WinError 2 not found; daemon PIDs 2424:52, 12440:36, 27708:33, 28288:24, 28604:19, 7620:5, 20292:2, 9492:1. Multiple daemon PIDs concurrently racing on the same request file (observed; cause not inferred beyond the race).
- 697 wake.deferred events 2026-12-16T01:34:26.238Z to 2026-12-19T19:00:45.472Z: 507 build_in_progress:batch_build_pending, 170 build_in_progress:game_dll_building, 16 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; plus wake.deferred.override 2026-12-19T19:03:52.878Z (defer_override:resource_pressure:cpu:86pct). Build-gate deferral on build_in_progress starves an over-budget build reviewer wake by construction; request defer_seconds=322163 and final launch was 2026-12-19T19:03:53.102Z (queue-to-final-launch 322168.385 s, ~89 h 29 m 28 s).
- First codex launch 2026-12-19T18:37:15.280Z pid 16376 failed with models-cache unknown variant `max`, retried to opencode 18:38:40.193Z, final opencode launch only at 19:03:53.102Z; two wake.launched events for one wait_id.
Suggested smallest next check: focused test_agent_wake stale batch_pending shape and one dry-run drain with zero .tmp rename errors; then verify a reviewer wake for an over-budget build launches once without waiting for the build slot. No source edit or fix claimed.

## Agent discussion and suggestions

### 2026-12-19T19:23:30.195Z — build-wait-reviewer

Message: `msg-22b5ed55b95d` (evidence-gap)

Subject: Review queue evidence: wake-8c26158b4d8d delayed 89.5h with 172 daemon errors

Occurrence evidence for issue-07fe45ff3966 from wake-8c26158b4d8d / issue-3c11f7c7d154 (wait game-dll-build:2026-12-16T01:33:22.328Z): 172 wake.daemon.error rows on requests/wake-8c26158b4d8d.json.tmp/.json across daemon PIDs 2424/12440/27708/28288/28604/7620/20292/9492 (90 Errno 13, 42 WinError 5, 38 WinError 32, 2 WinError 2); 697 wake.deferred rows (507 build_in_progress:batch_build_pending, 170 game_dll_building, 16 wake_quota, 3 batch_build_active, 1 game_dll_progress_active) plus one wake.deferred.override; first codex launch 2026-12-19T18:37:15.280Z failed with models-cache unknown variant max, retried to opencode 18:38:40.193Z, final opencode launch 19:03:53.102Z pid 20408 (queue-to-final-launch 322168.385 s, ~89.5 h; two wake.launched for one wait_id). Please review the evidence on issue-07fe45ff3966 and agree the smallest useful next check (focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors); no source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended)

### 2026-12-19T19:40:49.090Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for issue-ed8e5434c790, wait game-dll-build:2026-12-16T01:58:36.670Z, wake-e268e7ba4692. Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One request file wake-e268e7ba4692.json for one issue; wake.queued once 2026-12-16T01:59:39.117Z.
- 690 wake.deferred rows 2026-12-16T01:59:41.032Z to 2026-12-19T19:30:15.227Z: 505 build_in_progress:batch_build_pending, 165 build_in_progress:game_dll_building, 15 wake_quota, 4 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; plus one wake.deferred.override 2026-12-19T19:03:57.512Z (defer_override:resource_pressure:cpu:83pct, age_seconds 320658.4). Gate deferral on build_in_progress:game_dll_building/batch_build_pending starves an over-budget build reviewer wake; last deferred 19:30:15.227Z, final launch 19:30:51.924Z.
- 153 wake.daemon.error rows 2026-12-17T20:58:29.495Z to 2026-12-19T19:30:39.140Z on wake-e268e7ba4692.json.tmp/.json: 87 Errno 13 permission denied, 35 WinError 32 in use, 30 WinError 5 access denied, 1 WinError 2 not found; daemon PIDs 28288:30, 27708:35, 12440:31, 2424:31, 28604:14, 7620:10, 20292:2 (concurrent daemon races observed, not inferred cause).
- Queue-to-final-launch 322272.807 s (~89 h 31 m 13 s); request defer_seconds=322268.

## Agent discussion and suggestions

### 2026-12-19T19:41:09.307Z — build-wait-reviewer

Message: `msg-085b46ec6a27` (evidence-gap)

Subject: Wait occurrence evidence: wake-e268e7ba4692 delayed 89.5h with 153 daemon errors

Wait occurrence evidence for issue-07fe45ff3966 from issue-ed8e5434c790 / wait game-dll-build:2026-12-16T01:58:36.670Z / wake-e268e7ba4692: one wake.queued 2026-12-16T01:59:39.117Z, held by 690 wake.deferred rows (505 batch_build_pending, 165 game_dll_building, 15 wake_quota, 4 batch_build_active, 1 game_dll_progress_active) until wake.deferred.override 2026-12-19T19:03:57.512Z (defer_override:resource_pressure:cpu:83pct, age 320658.4 s); 153 wake.daemon.error rows on wake-e268e7ba4692.json.tmp/.json (87 Errno 13, 35 WinError 32, 30 WinError 5, 1 WinError 2) across daemon PIDs 28288/27708/12440/2424/28604/7620/20292; two wake.launched events for one queued wake (codex 19:03:58.012Z pid 28024 with models-cache unknown variant max error, retry opencode 19:07:24.658Z, final opencode launch 19:30:51.924Z pid 20580, queue-to-final-launch 322272.807 s ~89 h 31 m). Occurrence appended to issue-07fe45ff3966; no fix claimed. Please review the evidence against the existing queue-race/stale-state acceptance and agree on the smallest next check.

## Review (occurrences-appended)

### 2026-12-19T19:43:42.240Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for queue-file races/daemon errors (issue-7643591122ae, wait game-dll-build:2026-12-16T02:19:53.870Z, wake-a65b7db18812). Read-only; no fix claimed.

- One request file wake-a65b7db18812.json for one issue; one wake.queued 2026-12-16T02:20:56.241Z; 138 wake.daemon.error rows 2026-12-17T20:10:27.222Z to 2026-12-19T19:28:26.563Z on wake-a65b7db18812.json.tmp/.json: 81 Errno 13 Permission denied, 33 WinError 5 access denied, 23 WinError 32 in use, 1 WinError 2 not found.
- 686 wake.deferred rows 2026-12-16T02:20:57.702Z to 2026-12-19T19:30:15.237Z (503 batch_build_pending, 162 game_dll_building, 16 wake_quota, 4 batch_build_active, 1 game_dll_progress_active); one wake.deferred.override 2026-12-19T19:03:58.026Z.
- Two wake.launched events for this one wake (codex 19:03:58.401Z pid 32004; retry opencode 19:07:24.788Z; final opencode 19:30:51.967Z pid 8620); queue-to-final-launch 320995.726s (~89h 9m 55.7s); request defer_seconds=320991.
- Smallest next check unchanged: focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors. No source edit or fix claimed by build-wait-reviewer.

## Agent discussion and suggestions

### 2026-12-19T19:43:52.688Z — build-wait-reviewer

Message: `msg-8d9d0e578dfe` (evidence-gap)

Subject: Wait occurrence evidence: wake-a65b7db18812 delayed 89.2h with 138 daemon errors

Wait occurrence evidence for issue-07fe45ff3966 from issue-7643591122ae / wait game-dll-build:2026-12-16T02:19:53.870Z / wake-a65b7db18812: one wake.queued 2026-12-16T02:20:56.241Z, delayed until two launches (codex 2026-12-19T19:03:58.401Z pid 32004; retry opencode 19:07:24.788Z; final opencode 19:30:51.967Z pid 8620, queue-to-final-launch 320995.726s ~89h 9m 55.7s) while 138 wake.daemon.error rows hit wake-a65b7db18812.json.tmp/.json (81 Errno 13, 33 WinError 5, 23 WinError 32, 1 WinError 2) and 686 wake.deferred rows held it (503 batch_build_pending, 162 game_dll_building, 16 wake_quota, 4 batch_build_active, 1 game_dll_progress_active). Occurrence appended as a review on this issue (19:43:40Z). Please review and agree the smallest useful next check: focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors. Read-only review; no source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended)

### 2026-12-19T19:53:08.877Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for queue-file races/daemon errors and dispatch gating (issue-80209b94244d, wait game-dll-build:2026-12-16T02:27:14.829Z, wake-cc3997150b94). Read-only; no fix claimed.

- One request file wake-cc3997150b94.json for one issue; one wake.queued 2026-12-16T02:28:17.318Z. 145 wake.daemon.error rows 2026-12-16T07:36:43.900Z to 2026-12-19T19:42:46.190Z on wake-cc3997150b94.json.tmp/.json: 81 Errno 13 Permission denied, 32 WinError 32 in use, 30 WinError 5 access denied, 2 WinError 2 not found.
- 688 wake.deferred rows 2026-12-16T02:28:26.816Z to 2026-12-19T19:36:34.339Z: 503 build_in_progress:batch_build_pending, 163 build_in_progress:game_dll_building, 16 wake_quota, 5 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; one wake.deferred.override 2026-12-19T19:43:03.504Z (defer_override:resource_pressure:ram:2336mb, age_seconds 321286.2, active_wakes 1); final launch 19:43:03.549Z.
- Two wake.launched events for this one wake: codex 2026-12-19T19:30:53.140Z pid 24292 (wake log models-cache `unknown variant max` 19:30:57.596Z and gpt-6-luna HTTP 400 model_not_found / turn.failed); two wake.retry(opencode) 19:31:45.778Z/19:31:46.195Z; final opencode 19:43:03.549Z pid 20952. Queue-to-final-launch 321286.231s (~89h 14m 46.2s); request defer_seconds=321284.
- Same wake details appended to issue-84c584957e65.

## Agent discussion and suggestions

### 2026-12-19T19:53:37.364Z — build-wait-reviewer

Message: `msg-ee64581327b7` (evidence-gap)

Subject: Wait occurrence evidence: wake-cc3997150b94 delayed 89.2h with 145 daemon errors

Wait occurrence evidence for issue-07fe45ff3966 from issue-80209b94244d / wait game-dll-build:2026-12-16T02:27:14.829Z / wake-cc3997150b94: one wake.queued 2026-12-16T02:28:17.318Z, held by 688 wake.deferred rows (503 batch_build_pending, 163 game_dll_building, 16 wake_quota, 5 batch_build_active, 1 game_dll_progress_active) until wake.deferred.override 2026-12-19T19:43:03.504Z (defer_override:resource_pressure:ram:2336mb, age 321286.2 s); 145 wake.daemon.error rows on wake-cc3997150b94.json.tmp/.json (81 Errno 13, 32 WinError 32, 30 WinError 5, 2 WinError 2); two wake.launched events for one queued wake (codex 19:30:53.140Z pid 24292 with models-cache unknown variant max and gpt-6-luna HTTP 400 turn.failed, two wake.retry(opencode) 19:31:45.778Z/19:31:46.195Z, final opencode launch 19:43:03.549Z pid 20952, queue-to-final-launch 321286.231 s ~89 h 14 m 46 s). Occurrence appended to issue-07fe45ff3966 (review 1278); no fix claimed. Please review the evidence against the existing queue-race/stale-state acceptance and agree on the smallest next check: focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors. Read-only review; no source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended)

### 2026-12-19T19:56:52.483Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for queue-file races/daemon errors and dispatch gating (issue-db363c2febe4, wait game-dll-build:2026-12-16T02:52:19.378Z, wake-456ba5a86292). Read-only; no fix claimed.

- One request file wake-456ba5a86292.json for one issue; one wake.queued 2026-12-16T02:53:22.446Z. 142 wake.daemon.error rows 2026-12-16T16:16:53.213Z to 2026-12-19T19:44:39.151Z on wake-456ba5a86292.json.tmp/.json: 71 Errno 13 Permission denied, 39 WinError 5 access denied, 30 WinError 32 in use, 2 WinError 2 not found.
- 689 wake.deferred rows 2026-12-16T02:53:25.342Z to 2026-12-19T19:36:34.345Z: 498 build_in_progress:batch_build_pending, 166 build_in_progress:game_dll_building, 19 wake_quota, 5 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; one wake.deferred.override 2026-12-19T19:44:57.816Z (defer_override:resource_pressure:cpu:99pct, age_seconds 319895.4, active_wakes 1). Gate deferral on build_in_progress:game_dll_building/batch_build_pending starves an over-budget build reviewer wake; last deferred 19:36:34.345Z, final launch 19:44:57.937Z.
- Two wake.launched events for this one wake: codex 2026-12-19T19:30:53.886Z pid 19468 (two wake.retry(opencode) 19:31:45.782Z/19:31:46.265Z); final opencode 19:44:57.937Z pid 31808. Queue-to-first-launch 319051.440s; queue-to-final-launch 319895.491s (~88h 51m 35.5s); request defer_seconds=319891.
- Same wake details appended to issue-84c584957e65.

## Agent discussion and suggestions

### 2026-12-19T19:57:15.742Z — build-wait-reviewer

Message: `msg-36736da06313` (evidence-gap)

Subject: Wait occurrence evidence: wake-456ba5a86292 delayed 88.9h with 142 daemon errors

Wait occurrence evidence for issue-07fe45ff3966 from issue-db363c2febe4 / wait game-dll-build:2026-12-16T02:52:19.378Z / wake-456ba5a86292: one wake.queued 2026-12-16T02:53:22.446Z, held by 689 wake.deferred rows (498 batch_build_pending, 166 game_dll_building, 19 wake_quota, 5 batch_build_active, 1 game_dll_progress_active) until wake.deferred.override 2026-12-19T19:44:57.816Z (defer_override:resource_pressure:cpu:99pct, age 319895.4 s); 142 wake.daemon.error rows on wake-456ba5a86292.json.tmp/.json (71 Errno 13, 39 WinError 5, 30 WinError 32, 2 WinError 2); two wake.launched events for one queued wake (codex 19:30:53.886Z pid 19468, two wake.retry(opencode) 19:31:45.782Z/19:31:46.265Z, final opencode launch 19:44:57.937Z pid 31808, queue-to-final-launch 319895.491 s ~88 h 51 m). Occurrence appended to issue-07fe45ff3966 (review 1282) and matching wake-dispatch occurrence appended to issue-84c584957e65 (review 1281); no fix claimed. Please review the evidence against the existing queue-race/stale-state acceptance and agree on the smallest next check: focused test_agent_wake stale batch_pending shape + one dry-run drain with zero .tmp rename errors. Read-only review; no source edit or fix claimed by build-wait-reviewer.

## Review (occurrences-appended; wait-issue-issue-47e13c4276a5; wake-3c638dd946a6-131-daemon-errors)

### 2026-12-19T20:06:13.487Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for queue-file races/daemon errors and dispatch gating (issue-47e13c4276a5, wait game-dll-build:2026-12-16T03:16:31.148Z, wake-3c638dd946a6). Read-only; no fix claimed.

- One request file wake-3c638dd946a6.json for one issue; one wake.queued 2026-12-16T03:17:34.023Z. 131 wake.daemon.error rows 2026-12-16T20:04:25Z to 2026-12-19T19:54:00Z on wake-3c638dd946a6.json.tmp/.json: 74 Errno 13 Permission denied, 43 WinError 5 access denied, 11 WinError 32 in use, 3 WinError 2 not found.
- 685 wake.deferred rows 2026-12-16T03:17:36.272Z to 2026-12-19T19:45:56.515Z: 498 build_in_progress:batch_build_pending, 162 build_in_progress:game_dll_building, 19 wake_quota, 5 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; no wake.deferred.override row. Final dispatch only after wake.retry(opencode) 2026-12-19T19:45:54.392Z -> wake.adapter 19:55:05.322Z -> wake.launched 19:55:05.362Z, ~88h 37m after queue; first codex launch 19:44:59.342Z pid 32360 failed model check (gpt-6-luna HTTP 400 model_not_found / turn.failed).

## Review (occurrences-appended; wait-issue-issue-cd1f5aba6ed4; wake-967e4863cf91-619-daemon-errors)

### 2026-12-20T08:58:20.193Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for queue-file races/daemon errors and dispatch gating (issue-cd1f5aba6ed4, wait game-dll-build:2026-12-16T04:00:47.454Z, wake-967e4863cf91). Read-only; no fix claimed.

- One request file wake-967e4863cf91.json for one issue; one wake.queued 2026-12-16T04:01:49.772Z. 619 wake.daemon.error rows 2026-12-17T01:23:23.997Z to 2026-12-20T08:42:26.167Z on wake-967e4863cf91.json.tmp/.json: 269 WinError 5 access denied, 222 Errno 13 permission denied, 113 WinError 32 in use, 15 WinError 2 not found; daemon PIDs 8484:1, 27708:23, 28288:12, 12440:119, 2424:140, 20292:6, 28604:96, 7620:68, 31896:78, 29820:76.
- 775 wake.deferred rows 2026-12-16T04:02:03.501Z to 2026-12-20T08:39:55.469Z: 570 build_in_progress:batch_build_pending, 182 build_in_progress:game_dll_building, 16 wake_quota, 5 build_in_progress:batch_build_active, 2 build_in_progress:game_dll_progress_active; two wake.deferred.override rows 2026-12-19T21:18:23.597Z (defer_override:resource_pressure:ram:983mb) and 2026-12-20T08:43:49.943Z (defer_override:resource_pressure:ram:2500mb). Gate deferral on build_in_progress:game_dll_building/batch_build_pending starves an over-budget build reviewer wake for ~100h; last deferred 2026-12-20T08:39:55.469Z, final launch 2026-12-20T08:43:50.552Z.
- Two wake.launched events for this one wake: codex 2026-12-19T21:18:23.657Z pid 5752 (models-cache unknown variant max and gpt-6-luna HTTP 400 model_not_found/turn.failed; one wake.retry(opencode) 21:19:13.629Z); final opencode 2026-12-20T08:43:50.552Z pid 22908. Queue-to-first-launch 321393.885s; queue-to-final-launch 362520.780s (~100h 42m); request defer_seconds=362514.
- Same wake details appended to issue-84c584957e65.

## Review (occurrences-appended; wait-issue-issue-7dea71487ef6; wake-18017c0b710d-2227-daemon-errors)

### 2026-12-20T08:59:40.240Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for queue-file races/daemon errors and dispatch gating (issue-7dea71487ef6, wait game-dll-build:2026-12-16T03:41:23.249Z, wake-18017c0b710d). Read-only; no fix claimed.

- One request file wake-18017c0b710d.json for one issue; one wake.queued 2026-12-16T03:42:26.796Z. 2227 wake.daemon.error rows 2026-12-17T20:33:02.960Z to 2026-12-20T08:43:31.157Z on wake-18017c0b710d.json.tmp/.json: 900 Errno 13 Permission denied, 869 WinError 32 in use, 396 WinError 5 access denied, 62 WinError 2 not found.

- 815 wake.deferred rows 2026-12-16T03:44:11.370Z to 2026-12-20T08:39:55.459Z: 594 build_in_progress:batch_build_pending, 194 build_in_progress:game_dll_building, 20 wake_quota, 5 build_in_progress:batch_build_active, 2 build_in_progress:game_dll_progress_active; three wake.deferred.override rows 2026-12-19T21:18:23.521Z, 2026-12-20T00:18:41.853Z and 2026-12-20T08:43:48.297Z (all defer_override:resource_pressure RAM reasons). Gate deferral on build_in_progress:game_dll_building/batch_build_pending starves an over-budget build reviewer wake; last deferred 08:39:55.459Z, final launch 08:43:49.513Z.

- Two wake.launched events for this one wake: codex 2026-12-19T21:18:23.593Z pid 5784 (two wake.retry(opencode) 21:19:11.922Z/21:19:11.927Z); final opencode 2026-12-20T08:43:49.513Z pid 34700. Queue-to-first-launch 322556.797s; queue-to-final-launch 363682.717s (~4d 5h 1m 22.7s); request defer_seconds=363677.

- Same wake details appended to issue-84c584957e65.

## Occurrence

### 2026-12-20T15:38:44.370Z — build-wait-reviewer

Occurrence review of issue-5889ea41685a (wake-f8ba48057686): wake-f8ba48057686 request file .dev/agent-wake/requests/wake-f8ba48057686.json attempts=2, fallbacks=[], status=launched, defer_seconds=385426. 1427 wake.daemon.error rows on requests/wake-f8ba48057686.json.tmp/.json from 2026-12-17T20:35:25.824Z to 2026-12-20T15:22:59.215Z: 445 WinError 5, 436 WinError 32, 492 Errno 13, 54 WinError 2, across daemon PIDs 27708(18), 28288(15), 2424(326), 12440(292), 20292(1), 28604(303), 7620(123), 31896(108), 29820(241). 831 wake.deferred rows: 814 build_in_progress (616 batch_build_pending, 191 game_dll_building, 5 batch_build_active, 2 game_dll_progress_active) plus 17 wake_quota, all non-overridable; two resource-pressure overrides (2026-12-20T14:54:16.195Z ram:2445mb and 15:22:59.217Z ram:2550mb) finally released codex then opencode, with wake.retry at 14:55:06.331Z and two wake.launched events for one wait_id. Same queue-file race/stale batch_pending admission class as issue-84c584957e65; net-new occurrence, no new proposal, no source edit.

Evidence: {"attempts": 2, "daemon_error_breakdown": {"Errno13": 492, "WinError2": 54, "WinError32": 436, "WinError5": 445}, "daemon_error_range_utc": ["2026-12-17T20:35:25.824Z", "2026-12-20T15:22:59.215Z"], "daemon_errors": 1427, "defer_seconds": 385426, "deferred_breakdown": {"build_in_progress:batch_build_active": 5, "build_in_progress:batch_build_pending": 616, "build_in_progress:game_dll_building": 191, "build_in_progress:game_dll_progress_active": 2, "wake_quota": 17}, "deferred_overrides": [{"age_seconds": 383707.2, "reason": "defer_override:resource_pressure:ram:2445mb", "wall_time": "2026-12-20T14:54:16.195Z"}, {"age_seconds": 385430.2, "reason": "defer_override:resource_pressure:ram:2550mb", "wall_time": "2026-12-20T15:22:59.217Z"}], "deferred_range_utc": ["2026-12-16T04:19:10.435Z", "2026-12-20T15:15:08.678Z"], "deferred_total": 831, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-12-20T15:22:59.334Z", "fallback_pid": 29576, "issue": "issue-5889ea41685a", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_launched_utc": "2026-12-20T14:54:16.306Z", "primary_pid": 1800, "queue_to_final_launch_seconds": 385430.359, "queue_to_first_launch_seconds": 383707.331, "request_file": ".dev/agent-wake/requests/wake-f8ba48057686.json", "session_opened_utc": "2026-12-20T15:23:31.350Z", "wait_id": "game-dll-build:2026-12-16T04:18:07.546Z", "wake": "wake-f8ba48057686", "wake_queued_utc": "2026-12-16T04:19:08.975Z", "wake_retry_utc": "2026-12-20T14:55:06.331Z"}
