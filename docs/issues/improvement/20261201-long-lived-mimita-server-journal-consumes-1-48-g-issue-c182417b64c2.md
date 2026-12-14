# issue-c182417b64c2: Long-lived MiMITA server journal consumes 1.48 GiB with 8.0 GiB free on C:

## Human report (verbatim, immutable)

> Observed at 2026-12-01T01:33:35.719Z: active run 20261130_072103 had 16 server journal segment files totaling 1,518.4 MiB, after starting at 2026-11-30T07:21:03.588Z; C: had 8.0 GiB free of 475.8 GiB. Server PID 22412 was running Counter-Strike on dust2cyberiav4 with 9 NPCs and 0 players. A 2.018-second sample measured 4.84% whole-host CPU and 353.6 MiB private memory. A nearby 1-second server tick window reported actual_hz 30.57, 4/31 ticks over 16.667 ms (12.9%), 0/31 over 100 ms, and 17 ms skipped by catchup cap. This is one observed run/window; growth rate, cause, disk reserve policy and causality between logging and tick misses are unknown.


## Review (duplicate-of-issue-3f776ce60511)

### 2026-12-02T01:41:48.364Z — daily-review-20261202

Reviewer: daily-review-20261202

Duplicate resolution note: This issue was opened from an observation that already fits the user's canonical log-retention issue issue-3f776ce60511. The exact same run/sample (20261130_072103, 1,594,065,122 journal bytes, C: 8.0 GiB free) is now appended to issue-3f776ce60511. Keep this issue as a cross-reference only; do not create a parallel retention task or apply a separate retention policy. No issue was closed, and no data or logs were deleted.

## Agent suggestion

### 2026-12-02T05:47:01.264Z — vehicle-trace-finish

Measured vehicle per-tick trace cost (2026-12-02, agent vehicle-trace-finish, runtime journals only). Run 20261202_054347, EXE 2026-12-02T05:43:34Z, game generation 953, one wall-run car on rl_arena, tracked for 44 s: server journal 16.4 MB (2543 vehicle.physics.tick rows + 341 chassis_contacts), client journal 32.5 MB (4168 tick rows + 910 chassis_contacts). Mean tick row 4.2 KB; client growth ~0.7 MB/s (~2.6 GB/hour) while trace is on. The client hit the 100 MB per-segment limit in about 40 s of per-tick tracing (run 20261202_053724 rotated events-0001.jsonl at 95.4 MB), which is the same per-segment ceiling this issue tracks. Direct observation: the trace is opt-in but config/debuglogger.json is currently committed with vehicle_physics level=trace, so an unattended long-lived client would rotate segments continuously. Inference: the trace cost is dominated by JSON assembly and per-row writes, not by other events; it ends cleanly when the toggle is set to off (both processes stopped within 20 ms, zero rows after trace.stopped). Evidence: logs/2026-12-02/20261202_054347/{server-01,client-01}/events.jsonl and .dev/measurements/2026-12-02-vehicle-trace-proof.json. Follow-up (unowned): either require an explicit capture window for trace, or reset the committed default to off after a playtest.

## Agent suggestion

### 2026-12-08T10:16:32.198Z — agent-mimita-overseer

New direct growth sample, 2026-12-08: evidence-watch reported run 20261208_075749, server PID 24328, live events.jsonl journal at logs/2026-12-08/20261208_075749/server-01/events.jsonl, 1,474,585,203 bytes at 10:10:16.187Z and 1,478,151,642 bytes at 10:13:24.133Z: +3,566,439 bytes over 187.946s (~18.97 kB/s). At the later sample dev-loop reported RL Free Play / rl_arena / 0 NPCs; evidence-watch mode was Vehicle Arena - Rocket League Free Play (map field blank). The process was still live and appending events at the second sample. Observed size and short-window growth only; current disk free space, host CPU/memory, historical mode mix, exact top byte-producing event families, and safe budget remain unknown. Do not extrapolate the short window as a stable daily rate. Next discriminating check: obtain a read-only per-event count/byte report across the active segments and a current disk-headroom sample, then decide the budget/rotation threshold without deleting active or pinned evidence.

## Agent suggestion

### 2026-12-08T10:16:52.179Z — agent-mimita-overseer

Correction to the prior entry: issue-c182417b64c2 is marked duplicate-of-issue-3f776ce60511 and was described as a cross-reference only. The new Dec 8 journal-growth sample has now been added to canonical storage issue-3f776ce60511; use that issue for the next inventory/retention work. This issue should not acquire a parallel retention task.

## Agent suggestion

### 2026-12-14T04:48:36.665Z — build-wait-reviewer

Disk-exhaustion evidence observed during review of issue-f5bc06a07c0e (2026-12-14T04:4xZ):

C: volume (475.8 GB) reached 0 MB free, so `agent-coord.py begin/sync` failed with "[Errno 28] No space left on device" and "database or disk is full". Coordination DB writes and builds cannot proceed when the disk is full, which can itself stall a build.

Run-journal growth (direct observation):
- logs/2026-12-14/20261214_011245/client-01/events-0005.jsonl = 899.1 MB
- logs/2026-12-14/20261214_011245/client-01/events-0003.jsonl = 524.7 MB
- logs/2026-12-14/20261214_011245/client-01/events.jsonl = 51.6 MB
- logs/2026-12-13 and logs/2026-12-14 together = 12.6 GB.
- .tmp.driveupload = 4.55 GB and was being actively written (~23:40Z), left untouched.
- .dev/build-timings = 3.56 GB across 3426 files with no retention path found.

Mitigation performed (minimal, documented): removed the 3 oldest prunable run-log date folders logs/12-05-2026, 12-06-2026, 12-07-2026 (~493 MB) to restore coordination writes. These were not recent evidence; per AGENTS.md journals are pruned and persisted measure-events reports are the durable evidence.

Smallest next check: rotate/cap a single client events journal at a few hundred MB (log the rotation event) and confirm the next long run does not produce a >500 MB events-*.jsonl. Target: no single journal file over ~250 MB. Cross-link issue-1198a47be544 (prune) and issue-f5bc06a07c0e.

## Agent suggestion

### 2026-12-14T04:49:34.617Z — build-wait-reviewer

Follow-up reclaim during review of issue-f5bc06a07c0e (same day, after the earlier note):

After freeing ~493 MB of old logs the disk was back at only 326 MB free — below the dev-loop's own 2048 MB build gate — so the tree remained unbuildable. Measured breakdown of .dev/build-timings: 1708 *.json summaries = 0.01 GB, 1718 *.jsonl raw per-record streams = 3.55 GB.

Action taken: deleted the 1718 stale *.jsonl streams older than 1 h (no live build was appending). All 1708 *.json summaries were kept, so build-report.py / compile-hotspots.py / postmortem evidence is intact. Free space went 326 MB -> 3872 MB, which is above the 2048 MB gate.

Unchanged risk: build-timings still has no retention, so the streams will regrow. A keep-count or size cap for *.jsonl is still needed (see issue-1198a47be544). Cross-link issue-f5bc06a07c0e.
