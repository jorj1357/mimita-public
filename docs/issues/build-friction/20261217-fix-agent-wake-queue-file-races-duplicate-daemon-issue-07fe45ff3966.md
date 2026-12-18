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
