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

## Agent suggestion

### 2026-12-06T17:02:58.763Z — agent-mimita-overseer

User's exact request in this activation:
> how do we get events.jsonl to be smalelr? how big are the actual event fiels  can u like brainstorm or make an issue etc  suggetions about how to make it so events.jsonl has just what we need not just a bunch of stuff?

Evidence (direct, 2026-12-06 UTC):
- Live run 20261206_163217_01, map rl_arena, mode Vehicle Arena - Rocket League Free Play; client PID 26944 and server PID 26128. Both use EXE build identity 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4. Runtime game-DLL generation is not identified by the run manifest, so do not infer it from this EXE identity.
- At 2026-12-06T17:01:22Z, evidence-watch counted 1,402,270,909 client journal bytes and 1,676,151,884 server journal bytes across current journals and rotated segments: 3,078,422,793 bytes combined (~2.87 GiB) in a run about 29 minutes old. The active events.jsonl files alone were 73,662,365 client bytes and 53,929,927 server bytes at the sample; each process had multiple ~100,000,000-byte rotated segments. Config cap is 100,000,000 bytes per segment and 7,000,000,000 bytes per log tree.
- I parsed the last up-to-2 MB from each of the three newest segment/current files per process: 2,010 client records and 1,849 server records. vehicle.physics.tick was largest by bytes in both: client 911 rows / 4,511,507 bytes (mean ~4,952 bytes); server 995 / 4,896,346 bytes (mean ~4,921 bytes). Together this is ~9.41 MB across 1,906 rows in this bounded sample. This is not a complete run-wide event histogram or exact bytes-per-second measurement.
- Source locations: src/vehicles/vehicle-system.cpp emits vehicle.physics.tick at about line 7006; src/physics/physical-entity.cpp emits arena.ball.state around line 2790. The sample also contains repetitive vehicle.bounce, vehicle.attitude, vehicle.state, wheel.contact, chassis, and performance telemetry.

Inference: verbose per-tick vehicle telemetry is a major contributor in this run and appears in both client/server logs; the sample does not prove every run has the same mix. It is already material in a zero-NPC Rocket League run. Unknown: full-run event-type distribution, which fields each proof needs, and logging CPU/I/O cost.

Proposal (brainstorm only; no source/config change):
1. Define a lean default evidence contract: always retain lifecycle/config/mode changes, discrete interactions and failures, and low-rate summaries (for example 1 Hz). Detailed per-tick records stay off in ordinary runs.
2. Add explicit bounded capture profiles for investigations. A physics-proof profile can retain full tick detail for a short requested window or bounded rolling buffer, then flush around triggers (contact, landing, bounce, hitch, or explicit marker). Record profile, tick range, sampling/aggregation, and dropped/aggregated count.
3. Aggregate routine continuous state into time windows (min/max/mean/variance and transition counts) and emit on change/threshold crossing; avoid repeating unchanged wheel arrays and metadata. Keep discrete contact transitions and anomalous values lossless. Quantize only after a proof-specific tolerance is stated and validated.
4. Provide a journal report command/script that ranks event names by total bytes, count, mean/max row bytes, and rate, plus segments, malformed rows, and missing/dropped records. Search existing devscripts before adding anything.
5. Set per-profile byte/minute budgets from representative runs. Compare byte totals and event counts on the same scenario; verify all required proof events remain. Do not set final budgets until vehicle, NPC, and failure investigations are measured.

Risk: aggressive sampling could hide brief bad contacts or hitches and shrink the journal by destroying useful proof. Keep bounded trigger windows and loss counters; test against pinned real runs. Next action: telemetry owner confirms required fields/events per proof profile, searches existing analysis tools, then proposes a spec contract and acceptance numbers. This spans frames/ticks, so follow spec-first before implementation.

## Agent suggestion

### 2026-12-06T17:04:01.929Z — agent-mimita-overseer

Follow-up tool discovery: the repository already has devscripts/events-query.py. Its current CLI supports `--stats`, `--json`, `--top`, `--instance`, `--event`, and `--out`; the existing issue acceptance already names `events-query.py --stats`. This activation only checked `--help`, not a full-run histogram, so the byte/count sample above remains the measured mix. Recommendation: first run this analyzer against representative small and large runs and assess whether its output includes total bytes/counts and suitable event-rate detail; extend the existing owner/tool if needed instead of creating a parallel analyzer.
