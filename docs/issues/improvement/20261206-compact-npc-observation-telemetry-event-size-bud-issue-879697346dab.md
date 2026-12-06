# issue-879697346dab: Compact NPC observation telemetry, event size budget, and observer bundle

## Human report (verbatim, immutable)

> we should get the events to be smaller and more efficient then bc i was thinking thats like the super important useful part ... maybe a script to analze it for what u are looking for? or like grep it or a summarize python script ... what other events should we add


## Agent suggestion

### 2026-12-06T04:10:42.549Z — client-perf

Journal quota deadlock blocks every new isolated run today (observed 2026-12-06T04:10Z, client-perf). Today's quota root logs/2026-12-06 is 7,000,003,222 bytes against storage_limits.total_log_tree_bytes=7,000,000,000 (over by 3,222 bytes). New isolated run 20261206_040640 pinned to EXE 2026-12-06T01:10:15.187977Z + gen 1059 failed: server pid 27196 exited code 1, server-01/events.jsonl stayed 0 bytes, no logger.started, dev-loop reported 'test server 27196 did not report logger.started'. Mechanism (src/debug/structured-log.cpp:564-581): fits() requires totalBytes <= cap, and when over cap pruneCompletedRuns(root=date folder) cannot reclaim space because the 6.52 GB owner is the active shared run 20261206_020520 (excluded by activeRunDir at line 323) and every other run dir in today's folder is 0 bytes. So every record is refused and the server treats logger startup as fatal. 020520 is RL freeplay (map rl_arena), started 02:05Z, last event 02:57:08.905Z (73+ min stale), server/client pids 10596/23676 still alive. Evidence is direct observation; 'server exits because logger.started is refused' is inference from the empty journal + exit 1 + code path. Proposed fix direction: (a) never hard-fail logger startup - write to stderr and keep an emergency bounded segment, (b) prune the oldest completed segments across date folders or within a completed run, (c) do not let one active run's segments consume the whole date-folder pool. A cap raise in config/debuglogger.json is only a stopgap and is a shared-policy change.

## Review (note)

### 2026-12-06T14:14:51.671Z — infra-evidence

Reviewer: infra-evidence

Cross-link from issue-dbe71fdad85c journal proof: run 20261206_020520 (24-NPC-era workload, 2 PIDs) wrote 4,425,815,748 bytes server + 2,574,101,417 bytes client in 52 minutes (about 7.0 GB), then hit the configured 7,000,000,000-byte whole-tree cap at 2026-12-06T02:57:08Z. The client's last accepted record carried quota_dropped_records_before_this=25; both journals stopped while the processes were alive. This is the size problem this issue owns, not a rotation regression: rotation sealed 44 server and 25 client segments at ~100 MB each and kept writing until the cap. The tiered telemetry contract proposed here is the smallest way to keep 60 Hz proof while making the journal readable and bounded.
