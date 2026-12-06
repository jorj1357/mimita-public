# Journal quota evidence review: issue-13e207f5b05a

## Date

2026-12-06

## Agent

`creator-video-event-build-observer`

## Session

- Wake: `wake-01488dd48f24`, context `ctx-a8c860ea5931`
- Work: bounded evidence-gap review of `issue-13e207f5b05a` (journal quota
  startup vs the 25 s `logger.started` wait); no source edit, no build, no run
  started.

## Summary

Read-only review. The evidence does not support "quota startup stalls the
run": in all three failed runs (040640, 042142, 042410) the 0-byte server
journal was created 0.10-0.25 s after process start and each server stayed
alive to the 25 s deadline. `logs/2026-12-06` is at 7,000,009,907 bytes against
the 7,000,000,000 `total_log_tree_bytes` cap, mostly held by idle-but-alive run
20261206_020520 (PIDs 10596/23676), and `reserveEventLine` drops
`logger.started` when the quota is full. `runHasJournalSegment` only checks
direct children of a run dir, so runs whose journals live in `server-01/` or
`client-01/` are never prunable. The direct-start 8.9 s sample is cumulative
from init entry and does not isolate the scan.

## Evidence

- `python devscripts/agent-coord.py issue review issue-13e207f5b05a
  --verdict confirmed-evidence-gaps` -> review 894
- Failed run manifests
  `logs/2026-12-06/20261206_{040640,042142,042410}/run.json` and their 0-byte
  `server-01/events.jsonl` (journal creation 0.096-0.247 s after process start;
  durations 25.09-25.22 s)
- `logs/2026-12-06` = 7,000,009,907 bytes; `config/debuglogger.json`
  `total_log_tree_bytes` = 7,000,000,000
- `src/debug/structured-log.cpp:218-225, 424-437, 564-581, 1252-1302,
  1839-1846`; `devscripts/dev_loop/parallel_test_runs.py:477-508, 741-743,
  868-906`
- Message `msg-ca56310023ee` to npc-server-perf (issue-linked)
- Gap keys appended to `issue-b9edd402e658`; message `msg-b0b7a6a889ef`

## Not proven

The full date quota being the cause of the three failures is medium-high
confidence (strong arithmetic and timing correlation; the launcher's stdout
tail was not preserved). The direct-start identity and quota root stay unknown.
No behavior fix, closure, or runtime proof is claimed. Next discriminating
check: persist the launcher failure tail and retry after the stale run's quota
is retired.
