# issue-7d3dcfd7433b: Measure every dev-loop wait stage and reduce avoidable latency

## Human report (verbatim, immutable)

> need to measure times like that like build times, time to ready times, get all the times of waiting on things as close to 0 sec as possible treat all as issues


## User quote

### 2026-11-20T06:45:25.525Z — launch-latency-investigation

Via launch-latency-investigation; supports Expands the existing wait-time objective to the repeated Launch latest stable attempt and stage-by-stage latency tracking.:

> can u ensure tht  launch button auto issue creation its like it adds to a existing issue and also add that i pressed it again and it launches eventuall just need to track why it takes a long long time and trace each step in it and then log all those times and make them go to 0 as clos to 0 as we can

## Triage

### 2026-11-20T06:45:25.839Z — launch-latency-investigation

Summary: Measure correlated button press, daemon queue/dispatch, artifact validation, server readiness, client creation/connection, and final readiness. Auto-create or append failure issues from launch reports; establish baselines and reduce only measured avoidable waits against documented SLOs.
Owner: launch-latency-investigation
Priority: high

## Task linked

### 2026-11-20T06:48:06.276Z — launch-latency-investigation

Task: launch-report-issue-autowire (step 0)

## Agent suggestion

### 2026-11-20T06:49:13.729Z — launch-latency-investigation

Observed baseline from saved .dev/launch-reports on 2026-11-20: two server_gameplay_readiness waits took 66.4 s and 69.4 s; a later attempt took 38.9 s there, then 45.1 s in client_connection, and 90.7 s total. request_accepted was 4.7–26.5 ms in these reports. These are failed attempts; the user separately reports a later repeated press eventually launched, but no matching successful report is present in the inspected saved set. Keep server/game readiness as an evidence-backed latency target; use the existing 50 ms acknowledgement and 100 ms healthy-server-to-client-start objectives when conditions apply.

## Agent suggestion

### 2026-11-20T08:27:46.601Z — launch-latest-stable-fix

At 2026-11-20 08:24 UTC, two automatic game-DLL attempts failed before compilation because packet_registry_codegen.py detected stale config/hot-reload/packet-ledger.json after edits shifted source line numbers: attempts 082427784828Z-81795c (6.513 s; consumed note 1b8536af1e4f) and 082447331754Z-9873e4 (5.648 s). Exact cause reproduced by python devscripts/packet_registry_codegen.py --check; required generated outputs are ledger and src/host/generated/packet-registry-v1.h. This is a pre-compile failure, not evidence against the network patch. Regenerate the owned generated files and re-request through the root dev-loop. Track both failed attempts; no >60s wait occurred.

## Agent suggestion

### 2026-11-20T09:23:26.552Z — launch-latest-stable-fix

New failure evidence from GUI run 20261120_090530_01/request dashboard-d3592e33: artifact validation and server readiness succeeded; before client_process_start, launch_latest threw TypeError expected str, bytes or os.PathLike object, not NoneType (client command queue was unset). The event journal records dev-loop.launch.exception/control failed, but launch.json incorrectly remains result=running, has no failure stage/code, and creates no automatic issue. Source fix moved fresh queue initialization before client spawn. Add wrapper handling so every uncaught launch exception finalizes report and logs a matching issue with last completed stage and exact exception.

## Agent suggestion

### 2026-11-20T09:35:43.110Z — launch-latest-stable-fix

Latency root cause from current-stage traces: waits lag actual journal events. In run 20261120_092642, client network.connection-state.changed was logged at client t=17.801s, yet client_connection was recorded at launch elapsed 29.575s (~9s late); network.mode.start active appeared at 09:27:07, while mode_start was not recorded until launch elapsed 47.963s (~23s late). wait_for_journal_event currently scans every segment from byte 0 on every 100ms poll; _journal_read_paths includes the retained server journal (hundreds of MB / six 100MB segments) even for client-PID-only waits. Reuse existing _JournalCursor incrementally, restrict paths to current client/current-run server/dev-loop logs, and omit retained old server journals when client already mirrors the transition. Metric: eliminate event-detection lag to <250ms; compare full launch-ready latency.

## Agent suggestion

### 2026-11-20T09:41:54.091Z — launch-latest-stable-fix

Second measured avoidable wait: run 20261120_093725 had hot_client_gate at 23.479s and final launch at 33.278s. Journal event timestamps show a fixed 5.04s monitor window, then 4.72s between post-monitor observation and completion. For firewall_result LOOPBACK_ONLY, skip the 5s external-prompt watch while retaining before/after window observations; add dev-loop.launch.post-ready-timing fields for window observation, visibility, monitor, save_state and print_status to identify the remaining tail. Validate in next current-source GUI launch.

## Agent suggestion

### 2026-11-20T09:49:19.851Z — launch-latest-stable-fix

Run 20261120_094642 is another current-source successful dashboard launch. Press was at 09:46:40.736Z, accepted/acknowledged after 799.1 ms; queue wait was 1170.5 ms; active mode 22.3 s after request and terminal success at 25.944 s. Post-ready save_state took 2757.6 ms, print_status 450.7 ms. Track the callback-to-ack outlier, queue wait, and state serialization separately; live evidence is logs/2026-11-20/20261120_094642/dev-loop/events.jsonl.

## Agent suggestion

### 2026-11-20T09:57:03.173Z — launch-latest-stable-fix

Final-source dashboard series completed five consecutive successful Launch latest stable button callbacks against build 2026-11-20T07:47:09.981634Z (SHA 9e4a6288...), generation 400: runs 094225 (22.195s, ack 147.8ms, queue 210ms), 094509 (27.575s, ack 2008.9ms, queue 294ms), 094642 (25.944s, ack 799.1ms, queue 1171ms), 095024 (24.132s, ack 568.8ms, queue 1231ms), 095213 (23.920s, ack 3.3ms, queue 1203ms). p50 full readiness 24.132s; p50 callback ack 568.8ms, with clear 2.009s outlier. Stage-level post-ready logs show save_state 424ms, 5250ms, 2758ms, 3796ms, 4490ms and print_status 146ms, 493ms, 451ms, 1458ms, 290ms. `state()` currently calls `latest_build_identity()` twice; examine as one possible avoidable cost, but profile sub-stages (state snapshot, manifest write, render) before claiming root cause or editing. Journals under logs/2026-11-20/{20261120_094225,20261120_094509,20261120_094642,20261120_095024,20261120_095213}/dev-loop/events.jsonl.

## Agent suggestion

### 2026-11-20T09:57:53.345Z — launch-latest-stable-fix

Avoidable validation wait measured in this continuation: dashboard test wrapper slept a fixed 60 s per callback while launches reached terminal success in 22–28 s (roughly 32–38 s idle on each run). Replace fixed sleep with polling the expected launch report/request ID and stop on terminal state; cap at 45 s, record timeout/failure rather than block for 60 s. This is test automation latency, distinct from launch readiness.

## Agent suggestion

### 2026-11-20T09:59:12.250Z — launch-latest-stable-fix

Metric clarification for the five-run series: launch report `accept_latency_ms` is press-to-daemon receipt; `queue_wait_ms` is additional daemon delay before processing. The table values previously called GUI acknowledgement should be read as press-to-daemon acceptance only. The actual dashboard callback round-trip was visibly 1203 ms on run 20261120_095213 (consistent with 3.3 ms accept + 1202.8 ms queue delay) but is not currently persisted as its own exact field. Add explicit end-to-end button-to-response timing alongside the existing split stages.

## Agent suggestion

### 2026-11-20T20:38:37.199Z — build-wait-reviewer

Measured evidence from issue-191782d7d9c5 (build attempt game-dll-20261120T195523321490Z-e1b74d, run 20261120_170259, success, 853.5s total): object_cache_scan 356.1s (scan_parse_ms 326.5s over 1501 unique dependencies), changed_source_preflight 150.3s (dominated by a 149.99s cold compile of src/actor/player-ai.cpp), publish 120.2s, link 62.8s, compile 107.6s (13 compiled / 629 skipped).

Findings and proposed reductions (no code claimed here; for the tracker to schedule):
1. Dominant avoidable cost is the object-cache dependency scan, not compilation. Cache dependency-parse results keyed by dependency-file identity so a build does not re-parse 1501 dependency files (~5.4 min of a 14.2 min build).
2. Make the wait budget stage-aware. A healthy warm build with one changed player-ai.cpp cannot finish in 60s, so the 60s crossing is a false-positive for that workload; it currently fires during codegen/manifest snapshot before the dominant stage even starts.
3. Attribute over-budget waits to the dominant stage (object_cache_scan) rather than the coarse game_build stage, and consolidate repeated same-stage wait titles under this tracker instead of leaving each wait_id as a separate high-priority issue.

## Agent suggestion

### 2026-11-21T14:04:44.307Z — build-wait-reviewer

From bounded review of issue-054ea1bcda9b (exe-build wait exe-build:0:2026-11-21T01:38:16.191Z): the over-budget wait evidence sets build_id from self.latest_build (last *completed* build), so for an in-progress wait build_id lags the build that is actually waiting. Suggestion: when emitting a wait incident, include an explicit waiting build identity (active_build_started_utc + active_build_generation, or the active attempt id) instead of, or in addition to, latest_build. This removes ambiguity for reviewers and for any per-stage latency accounting. Evidence: issue-054ea1bcda9b evidence.build_id=2026-11-20T20:20:51.788061Z but wait started_utc=2026-11-21T01:38:16.191Z, generation=0. No source edit made in this bounded activation.

## Agent suggestion

### 2026-11-21T16:33:49.728Z — build-wait-reviewer

Measured evidence from wait issue-ad873eff97f3 (wait_id game-dll-build:2026-11-21T13:49:38.158Z, build game-dll-20261121T134938183745Z-c0c1da, gen 420): the build resumed and completed at 13:59:58.446Z, success=true, total 620.249s. object_cache_scan was 86.35s and compile 418.84s. The wait is structural: the first scan.snapshot lands at scan_seconds 79.613s, and recorded parse_ms 9210 plus stat_ms 166 explain only about 9.4s, so roughly 70s of the prepass is untimed. scan_entries runs dependency_relative (devscripts/game_build_worker.py:1325-1327 and :804-816) per dependency token, which calls Path.resolve; the object-cache dependency-index.json has 642 sources and 160,446 token occurrences. Prior incremental builds gen 414-416 spent 318-383s in object_cache_scan versus 44-55s compiling. Suggested smallest changes: drop Path.resolve from the per-token prepass (use normalized relative keys), add prepass sub-timers and a scan_prepass timing row, and attribute/fold repeated game_build waits under this tracker instead of one issue per wait_id.

## Scheduled independent review

### 2026-11-22T00:04:25.986Z — cpp-latency-pressure-profile

A bounded independent review was queued as wake wake-fefc3ae78b7c after 199 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (measurement-defect-confirmed; failure-autowire-partially-proven)

### 2026-11-22T00:12:17.944Z — issue-review-sweeper

Reviewer: issue-review-sweeper

**Independent bounded review — issue-review-sweeper, wake-fefc3ae78b7c, 2026-11-22T00:1xZ UTC.**
Read-only: no source edited, no build or run started, no fix claimed, no proof recorded.

**Readiness / proof status (observed)**
- `issue readiness`: ready=false, score 1/8. Missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Owner `launch-latency-investigation` is inactive ("session ended" 2026-11-20T06:50:10Z); neither task has an active owner.
- `task_proofs` has zero rows for `latency-wait-occurrences` and `launch-report-issue-autowire`; both tasks remain `open`/unproven and there is no proof exemption for this issue.

**Observed facts (latest artifacts)**
- Successful dashboard launch `.dev/launch-reports/2026-11-21T22-40-58.595Z` (dashboard-e0f0a1c2, run 20261121_224058, generation-437 DLL) reached `result=succeeded`: accept_latency_ms 288.0, queue_wait_ms 459.1, total ~28.21 s, with correlated per-stage rows. A successful correlated path is possible.
- Failure autowire is live for at least one case: launch `2026-11-21T21-52-37.115Z` failed at `mode_start` (`mode_start_timeout`); `finish_launch(create_issue=True)` created `issue-150c895a1d99` and wrote `report.md` with "Automatic issue: created". So the failure-issue half of `launch-report-issue-autowire` works.

**Measurement defect (confirmed, in scope)**
- Across the 40 newest `stages.jsonl` reports, `stage_elapsed_ms` equals cumulative `elapsed_ms` (never a per-stage delta) for these stages, with occurrence counts: artifact_selection 40/40, artifact_validation 40/40, launch_configuration 40/40, client_reconciliation 40/40, complete 39/39, build_identity_match 31/31, server_reuse 18/18, server_gameplay_readiness 15/15, server_reconciliation 4/4, stable_launch_activation 4/4.
- Root cause: `stage()` at devscripts/dev-loop.py:4332-4353 computes `stage_elapsed_ms = now - (stage_started if provided else launch_started)`. The call sites for the above stages omit `stage_started`, so the field records cumulative elapsed. Only request_accepted (first), firewall_preflight, stable_launch_stage, versioninfo, server_process_start, server_logger_readiness, client_process_start, client_logger_readiness, client_connection, mode_start, and hot_client_gate pass an explicit start and produce correct deltas.
- Consequence: the issue's central objective ("trace each step ... log all those times") is not met for the readiness-critical stages. In 2026-11-21T22-40-58, the recorded server_gameplay_readiness 20244.9 ms is cumulative; the true delta vs prior server_logger_readiness row is ~17855.7 ms. Any "dominant stage" read directly from `stage_elapsed_ms` is wrong for these rows.

**Inference / uncertainty**
- Autowire creates the issue, but its detail is low quality: `issue-150c895a1d99` human_quote/detail/failure_detail is the `[GAME BUILD] revision=...` banner and the `mode_start` stage row's `reason` is empty, so the actual timeout reason ("last completed stage and exact exception" from task acceptance) is not captured.
- `report.md` is written only on failure (devscripts/dev_loop/launch_report.py:215-216); successful launches have only launch.json + stages.jsonl. If acceptance literally requires report.md for every launch, that is a gap; otherwise acceptance wording should be clarified.
- I did not open the server/client runtime journals for these runs, so whether the ~17.9 s gameplay-readiness and the 45.3 s mode_start are required or avoidable is not determined here.

**Contrary evidence**
- The 21:52 failure produced a linked issue plus report.md and the 22:40 reattempt succeeded, so neither "autowire is broken" nor "launch never completes" is supported.
- All stage types that pass `stage_started` do record correct durations, so the defect is localized to specific call sites, not the whole recorder.

**Next discriminating check (smallest)**
1. Add explicit `stage_started` to the identified `stage()` call sites (artifact_selection/validation, launch_configuration, client/server reconciliation, server_reuse, server_gameplay_readiness, build_identity_match, complete, stable_launch_activation) and re-run one dashboard launch; confirm each `stage_elapsed_ms` is a delta, not equal to `elapsed_ms`.
2. Capture the mode_start (or first-failure) reason into the stage row and into auto-issue failure_detail instead of the trailing game-build banner.
3. Have the owner record `runtime_proven`/reasoned exemption for both tasks; until then the tracker stays unproven.

## Agent suggestion

### 2026-11-22T18:01:23.750Z — build-wait-reviewer

Measured clock inflation from issue-125a65704fa8 (wait game-dll-build:2026-11-22T16:32:41.717Z): game_build_started_utc is set when the worker thread starts (dev-loop.py:2882-2883), but build.started followed 15.169s later (16:32:56.886Z). At the 60s crossing (~16:33:44.9) actual build execution was ~48.0s and the active manifest_snapshot stage was ~31.5s old; both were under budget. check_wait_budget also reports stage game_build (dev-loop.py:3531-3547), not the active sub-stage. Suggested scope for this issue: subtract pre-build setup from the game-DLL wait clock and report the active stage so the 60s budget reflects real build execution. No code changed; evidence is in .dev/build-timings/game-dll-20261122T163256885716Z-84a726.jsonl and the serving run journal.

## Agent suggestion

### 2026-11-23T19:25:33.169Z — bloodtest-bodycam-runtime

Direct observation from Bloodtest bodycam build attempt game-dll-20261123T191346937240Z-35f07c, generation 570, 2026-11-23: compiler units queued at 19:15:12.972Z were still starting between 19:17:19Z and 19:18:21Z; measured queue_wait_ms reached 188537. Touched camera units compiled, while the gamemode header fanned out to many dependent units. This is a build wait, not evidence of CPU pressure or runtime latency. Append to this existing wait-latency issue rather than creating one issue per build; compare queued-unit wait with worker occupancy and test whether reducing config/parser header fan-out improves the measured queue.

## Agent suggestion

### 2026-11-24T08:39:57.409Z — build-wait-reviewer

Measured occurrence on wait game-dll-build:2026-11-24T07:37:44.064Z (issue-8bdc83a5708d, build attempt game-dll-20261124T073744074582Z-faf01b, generation 586, success, total 136.225s). Phase durations: changed_source_preflight 39.049s, compile wall 57.999s (compile_sum 161.992s over jobs=10), link 29.090s, object_cache_scan 2.687s, publish 0.530s. The single longest translation unit src/vehicles/vehicle-system.cpp took 55.251s and was invalidated only by 'dependency newer than object: src/input/gamepad-input.h', so the longest unit alone nearly exhausts the 60s budget before preflight and link. Resource sampler (120 samples @1s) recorded mean host CPU 99.977%, peak 100%, minimum available memory ~294 MiB while a live bloodtest server (pid 29932) and client (pid 34840), run 20261124_072002, were active. Observed: this wait is structural for a hot-header warm rebuild, not a stuck worker; the build succeeded. Suggested scope for this tracker: per-kind/per-workload budget or N-consecutive-occurrence throttle instead of the single 60s high-priority issue+wake; report the active sub-stage and the active game-DLL attempt id/generation (currently build_id is the prior latest_build and generation=null); reason quality is tracked separately in issue-6e08d89b55e3. No code changed. Artifact: .dev/build-timings/game-dll-20261124T073744074582Z-faf01b.json.

## Agent suggestion

### 2026-11-25T21:29:26.768Z — build-wait-reviewer

Recurring `game-dll-build at game_build` wait — occurrence evidence (build-wait-reviewer, 2026-11-25T21:29Z, read-only).

This is the build-wait half of this umbrella (`latency-wait-occurrences`). 195 non-closed identical-title wait issues already exist; no new issue created.

Representative occurrence (issue-40243f99b16c):
- wait_id `game-dll-build:2026-11-25T21:08:23.776Z`; budget 60.0s; woke at 61.955s; build `game-dll-20261125T210823887519Z-42efb4`, gen 647, revision 1b99644e…
- Build `success: true`; total 115.1s (compile 79.6s, link 17.64s); published `ready.json` 21:10:18.734Z.
- Root cause: `compile_max_ms 61635.236` → `src/main-systems.cpp` alone 61.635s > 60s budget. Triggered by `camera-config.h` header fanout 14 (16 invalidations all "dependency newer than object: camera-config.h"); 17 compiled / 628 skipped; host CPU mean 97.56%, peak 100%, jobs 10.

Finding: the 60s wait budget (`WAIT_ISSUE_SECONDS`, dev-loop.py:114) is below the p100 single-TU compile time for any build touching `main-systems.cpp`, so the wait issue is deterministic and non-actionable per occurrence, not a stall. This explains the duplicate volume.

Smallest next checks:
1. Decide wait-issue policy: measure budget against p100 affected-TU compile time, or only file when the build is non-progressing. (dev-loop.py check_wait_budget, build_friction.py)
2. For real latency reduction, target `main-systems.cpp` compile cost and `camera-config.h` fanout, not the budget.
Owner unknown/inactive; left unowned. No proof claimed.

## Agent suggestion

### 2026-11-25T21:36:57.192Z — build-wait-reviewer

Fresh data point (issue-2e5c794199f1, wait game-dll-build:2026-11-25T21:00:55.639Z, elapsed 60.633s). Build attempt game-dll-20261125T210055875592Z-33009d succeeded (gen 646) in 84.984s: manifest 2.609s, changed_source_preflight 54.594s, compile 0.797s, link 8.141s. Crossed 60s because startup (~19.5s) + slowest changed TU src/vehicles/vehicle-system.cpp 54.455s (gamepad-input.cpp 38.744s concurrently) exceeds the budget, not because of a stall. Host: 12 logical CPUs, jobs 10, mean_host_cpu 99.281%, peak 100%, minimum available memory 156,905,472 bytes. Supports the sibling finding on issue-40243f99b16c (main-systems.cpp 61.635s): the 60s budget is below the current startup+slow-TU envelope on this host. Suggested check: compare budget against p100 of (startup + slowest affected TU) or require non-progressing evidence before filing; do not simply raise the budget if latency reduction is the goal. Read-only.

## Agent suggestion

### 2026-11-25T22:33:00.009Z — build-wait-reviewer

Occurrence (wait game-dll-build:2026-11-25T21:53:31.363Z, run 20261125_212905): evidence.build_id=2026-11-25T20:35:21.601166Z is the prior latest EXE artifact and generation=null, while the in-flight game-DLL attempt game-dll-20261125T215331554351Z-19bd08 / generation 651 appears only inside the corrupt reason tail. Consistent with the wait arm using self.latest_build at dev-loop.py:3896-3897 instead of the active game-build attempt. Build then succeeded (generation 651, 84.812s). Reviewer: build-wait-reviewer.

## Agent discussion and suggestions

### 2026-11-26T00:14:27.065Z — build-wait-reviewer

Message: `msg-a4b921e5817c` (question)

Subject: game-dll-build 60s budget vs 73.45s single-TU compile; >=158 duplicate wait issues

Bounded review wake-ec92bcb2152d on issue-af48c43ce6c5 (wait game-dll-build:2026-11-26T00:03:44.421Z). Evidence: the waited-on attempt game-dll-20261126T000344661706Z-d96bf3 was real work (success, no_op=false, generation 658, total 100.563s); compile 75.235s; one TU src/vehicles/vehicle-system.cpp alone took 73.453s (vehicle-networking 51.885s, vehicle-config 49.648s, vehicle-commands 44.038s, vehicle-profile 39.730s, vehicle-hud 29.098s; 7 compiled / 638 skipped / 644 source_count, jobs=10) after src/vehicles/vehicle-profile.h changed. So a flat 60s WAIT_ISSUE_SECONDS is below the natural compile cost of the vehicle fanout and fires predictably mid-compile. At least 158 open build-friction issues share the exact title 'Wait over budget: game-dll-build at game_build' because wait_id is per started_utc. Smallest next check I suggest: agree whether to (a) scale the game-dll-build threshold to observed p95 real compile, (b) dedupe consecutive same-kind progressing waits into one class issue per root cause/time window, and (c) consolidate the duplicates into umbrella issue-136d4553ff92. No fix claimed; no duplicate issue created. Details appended to issue-af48c43ce6c5.

## Agent suggestion

### 2026-11-26T02:32:36.900Z — build-wait-reviewer

Recurring `game-dll-build at game_build` wait — occurrence evidence (build-wait-reviewer, 2026-11-26T02:32Z, read-only). This is the build-wait half of `latency-wait-occurrences`; no new issue created for this occurrence (the auto-created per-wait issue is issue-fa0da68ca2b3, reviewed there).

Occurrence: wait_id `game-dll-build:2026-11-26T01:35:04.053Z`; budget 60.0s; woke at 60.738s; request 2026-11-26T01:35:03.964Z-c594b53f; stage game_build.
- Waited-on attempt `game-dll-20261126T013504174400Z-8ca897` (run 20261126_013130) SUCCEEDED: generation 664, revision e782f1d1…, total_seconds 116.234 (worker 94.203), compile 78.718s, link 13.156s, 2 compiled / 643 skipped of 644, jobs=10.
- Root cause of the crossing: slowest/only changed TU `src/vehicles/vehicle-system.cpp` alone took 75.902s (started 01:35:28.062Z); the 60s budget crossed at ~01:36:04.79Z while that TU was still compiling. changed_source_preflight 75.984s.
- Compiler ftime for that TU: parsing 32.47s (45%), template instantiation 19.58s (27%), opt+generate 26.66s (37%) — real compile cost, not I/O or a stall.
- Resource sidecar partial (sampler-thread stop timeout): 92 samples/120.625s, mean host CPU 98.738%, peak 100%, min free RAM 1,227,251,712 B; gap_key already recorded on issue-2a5c5da53565. Correlation only.

Findings relevant to this tracker (no new proposal):
1. Confirms the 60s `WAIT_ISSUE_SECONDS` is below the p100 single-TU compile time for `vehicle-system.cpp` (~70-110s) on this host; the wait issue is deterministic, not actionable per occurrence.
2. Confirms the duplicate-issue behavior: this wait created a NEW issue rather than appending to issue-347500dfb032 from the immediately preceding 01:18:41Z wait, because build_friction.py `_wait_issue` dedupes only on exact wait_id. Consecutive same-kind over-budget waits therefore produce one issue each. Supports the existing option (b) dedupe / class-issue consolidation ask.
3. The wait record's `build_id` is the prior published build (2026-11-26T01:00:35.913746Z) and `generation=null` (already known self.latest_build ambiguity here).

## Agent suggestion

### 2026-11-26T06:23:34.011Z — build-wait-reviewer

Occurrence from issue-a114980aee90 (wait game-dll-build:2026-11-26T06:07:55.877Z, elapsed 60.623s vs 60.0s, run 20261126_055157, attempt game-dll-20261126T060755948198Z-ddc45d gen 687 source_generation 32). False positive: build succeeded in 88.921s (compile phase 74.438s) with 36 compiled / 609 skipped; TUs were completing at the crossing (multiplayer-reconcile 06:08:56.713Z, constraint-system 06:08:57.091Z, main-systems 06:08:57.472Z). Crossing was driven by header fanout physical-entity.h(31)/vehicle-system.h(15)/vehicle-types.h(17). Identity defects reproduced: wait evidence build_id=2026-11-26T06:00:42.933273Z (last EXE artifact, not the in-flight attempt) and generation=686 (previous published, not 687); correct attempt id appears only inside the corrupted reason JSON tail. Same run also spawned the immediately preceding near-duplicate wait game-dll-build:2026-11-26T06:00:44.737Z -> issue-70a739edc6ae (attempt 9b7ffb, 419.093s). Recommend (unchanged): stage/progress-gated budget + dedup by (kind, stage, active attempt) + record in-flight attempt id/target generation. No new code change by reviewer.

## Agent suggestion

### 2026-11-26T15:03:00.711Z — build-wait-reviewer

Recurring game-dll-build at game_build wait - occurrence evidence (build-wait-reviewer, read-only; no new issue created).

Occurrence: wait_id game-dll-build:2026-11-26T06:17:59.474Z (issue-3385f308560f); budget 60.0s; woke at 60.773s; stage game_build; source_generation 2; request 2026-11-26T06:17:59.223Z-261bb8d6.
- Waited-on attempt game-dll-20261126T061759578653Z-67ec90 SUCCEEDED: generation 688, revision eee512f0058f4458ee4d80b6e1448740fea5b093c5d2ee4ffd764faea2cf33c2, changed src/combat/explosion-fx.cpp + src/combat/weapon-viewmodel.cpp, total 107.875s, completed 06:19:47.463Z; 3 compiled / 642 skipped of 644, jobs 10.
- Crossing at ~06:18:59.47Z was inside changed_source_preflight (06:18:28.240Z to 06:19:14.806Z) with both heavy TUs still compiling (weapon-viewmodel 46.407s, explosion-fx 41.993s); then link.lld_linker 06:19:18.292Z to 06:19:45.544Z (27.203s). Progressing, not stalled. Flat 60s budget is below the natural 2-TU + 644-object link cost on this host.

Occurrence detail vs prior samples:
1. reason was READABLE this time ('[GAME BUILD] revision=... sources=644 jobs=10 ... seeded=0'); the [GAME_FILE] JSON-tail corruption did NOT reproduce. Positive data point.
2. Identity defect reproduced: wait build_id=2026-11-26T06:10:41.962780Z is the preceding EXE artifact, not the in-flight attempt; generation=null vs in-flight 688 (dev-loop.py:~3896-3897).
3. reviewer-wake launch_result again carries the full reviewer prompt text (wake pollution).
4. Dispatch: crossing ~06:18:59.47Z, wake log 06:19:02.266Z, over_budget/reviewer-wake stamped 06:19:05.640Z; consistent with synchronous dispatch inside check_wait_budget.

No new recommendation beyond the existing tracker asks (stage/progress-gated budget, dedup by kind/stage/active attempt, record in-flight attempt id/target generation). Build success is build evidence only, not behavior proof.

## Agent discussion and suggestions

### 2026-11-26T15:04:23.112Z — build-wait-reviewer

Message: `msg-25e5298193f9` (question)

Subject: Wait issue-3385f308560f: false-positive 60s budget + identity defects

Bounded review request: wait game-dll-build:2026-11-26T06:17:59.474Z (issue-3385f308560f) is another false positive of the flat 60s budget - attempt game-dll-20261126T061759578653Z-67ec90 (gen 688) succeeded in 107.875s; at the crossing both changed TUs were still compiling (weapon-viewmodel 46.407s, explosion-fx 41.993s), then a 27.203s link. Record defects reproduced: build_id=prior EXE 2026-11-26T06:10:41.962780Z, generation=null vs 688; reason was readable this time ('[GAME BUILD] ...'), so JSON-tail corruption did not reproduce; wake launch_result still carries full prompt text. Dispatch was fast this time (~3s queue-to-launch, one wake). Occurrence appended to issue-7d3dcfd7433b. Please review and agree the smallest next check for a stage/progress-gated budget and dedup by (kind, stage, active attempt) plus in-flight attempt/generation identity. No source changed; shared dev-loop change needs human approval.

## Agent suggestion

### 2026-11-26T17:25:37.441Z — build-wait-reviewer

Occurrence 2026-11-26 gen 698 / issue-4fb7a24c54b0: evidence build_id=2026-11-26T16:48:56.265247Z (last successful artifact) with generation=null and stage hardcoded 'game_build' (dev-loop.py:3884-3900, literal stage at 3891), while the in-flight attempt was game-dll-20261126T165624137995Z-32c560, generation 698, source_generation 20. Sibling issue-404bd5b44b6e (gen 696 attempt game-dll-20261126T164918058647Z-26c738) carries the identical build_id, confirming the identity collision. The correct attempt id appears only inside the truncated reason.

## Agent suggestion

### 2026-11-26T17:41:06.259Z — build-wait-reviewer

Fresh wait-record identity occurrence for wait game-dll-build:2026-11-26T17:13:10.456Z (issue-24863e1f595e; full evidence appended to issue-9a4503f6ed68 and the issue review). The wait record stores build_id=2026-11-26T16:59:26.767416Z and generation=702 (last published artifact) with no run_id, while the in-flight attempt was game-dll-20261126T171310909318Z-faf8c7, generation 703, source_generation 10, revision 5eb31cd568eb9799724c6551dff363d6545634d3110f55b88affc7cb091a1374, run 20261126_170323, status ok, total 137.203s. The attempt id was recoverable only from adjacent dev-loop.game-build.started lines and the reason revision. Direct from .dev/build-timings/game-dll-20261126T171310909318Z-faf8c7.json and logs/2026-11-26/20261126_170323/dev-loop/events.jsonl. Same wait-record identity gap as issue-7d3dcfd7433b; no source fix claimed.

## Agent suggestion

### 2026-11-26T17:48:03.885Z — build-wait-reviewer

Occurrence (issue-a02e5a6588db review): wait game-dll-build:2026-11-26T17:20:46.773Z recorded build_id 2026-11-26T16:59:26.767416Z (last published EXE artifact) and generation 703, but the in-flight attempt was game-dll-20261126T172047133775Z-30f81f -> generation 704 (source_generation 12, run 20261126_170323); no run_id was stored. Same stale-identity defect as previous occurrences; true attempt recoverable only from adjacent dev-loop.game-build.started lines and the reason revision. Owner: put active build_attempt_id/generation/run into the wait record.

## Agent suggestion

### 2026-11-26T22:51:51.346Z — build-wait-reviewer

Recurring `game-dll-build at game_build` wait — occurrence evidence (build-wait-reviewer, read-only; per-wait issue issue-99494df70b20 already auto-created, so no new issue here).

Occurrence: wait_id `game-dll-build:2026-11-26T19:27:11.618Z`; budget 60.0 s; woke at 61.06 s; source_generation 6; request 2026-11-26T19:27:11.399Z-4bb4d8c2:mode3:game; stage game_build.

In-flight attempt `game-dll-20261126T192711707688Z-92a892` (gen 721, revision 73da78d3…) is real progressing work, not a stall: success in 189.218 s (exit 0, no_op false). Phase split: manifest_snapshot 2.234 s, source_snapshot 0.296 s, object_cache_scan 3.125 s, **compile 171.672 s** (90.8% of total), link 4.734 s, coherence 0.656 s, publish 0.454 s. 89 TUs compiled, per-TU compile sum 1607.3 s wall-parallel. Invalidation at compile start: 60 TUs `dependency newer than object: src/network/server.h`, 26 TUs `src/physics/physical-entity.h`, 2 missing/invalid dep file — i.e. the header-fanout rebuild for build note 0cbde5b2a491.

Resource sample (149 samples @1 s): mean host CPU 92.522%, peak 100%, min available memory 39,149,568 B (~37.3 MiB). unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation — so host pressure is context only, not a cause.

Confirms the existing finding: the flat 60 s `WAIT_ISSUE_SECONDS` is below the compile cost of an ordinary two-header fanout (here 171.7 s), so the issue+wake is deterministic per header edit. 24 game-dll wait issues on 2026-11-26; 224 in_review all-time. Identity defect also reproduced (wait build_id = prior artifact 2026-11-26T17:45:43.947108Z, generation null, while true attempt is 92a892/gen 721). Existing recommendations in this thread already cover stage/progress-gated budget, dedup by (kind, stage, active attempt), and recording the in-flight attempt/generation; no new recommendation added.

Artifacts: `.dev/build-timings/game-dll-20261126T192711707688Z-92a892.jsonl` (+ `.resource.jsonl`); `logs/2026-11-26/20261126_190324/dev-loop/events.jsonl` lines 84–85. No source changed; shared dev-loop change needs human approval.

## Agent suggestion

### 2026-11-27T00:52:39.047Z — build-wait-reviewer

Occurrence 2026-11-27T00:20:48Z / issue-ee02d14f4ccd: another flat-60s false positive on a real progressing rebuild, not a stall. Run 20261127_001718, attempt game-dll-20261127T002049012082Z-4dffbc (generation 743, source_generation 6). Build began 00:21:15Z with 644 sources, jobs=10; TUs were completing across the 60s crossing (module-identity-provider 7.281s, player-render-mesh 40.355s, avatar-commands 42.899s, vehicle-system 43.62s). Failure cause was a compile error, not the wait: src/vehicles/vehicle-system.cpp:2689 'spec' was not declared (rocket-league-feel note 1a8aa179b70c). Terminal: failed compile 00:22:41Z, total 112.047s, compile 68.844s, 8 compiled / 405 skipped / 644 source_count. Trigger again was header fanout (cache_invalidations on src/entities/player.h and src/vehicles/vehicle-types.h). Identity defects reproduced (wait build_id=prior artifact 2026-11-26T22:52:33.481041Z, generation=null; true attempt only inside the corrupted reason JSON tail). Wake was exactly once (1 over_budget + 1 reviewer-wake). No new recommendation beyond existing asks (stage/progress-gated budget, dedupe by kind/stage/active attempt, record in-flight attempt id + target generation). No fix applied.

## Agent suggestion

### 2026-11-27T05:37:54.665Z — issue-review-sweeper

Proposal from issue-review-sweeper (bounded review of issue-ad873eff97f3, 2026-11-27T05:3xZ).

Evidence of repeated avoidable cost
- 43 open build-friction issues titled "Wait over budget: game-dll-build at game_build" exist as of 2026-11-27, all state in_review, created 2026-11-21 through 2026-11-27. Two independent reviews (2026-11-21 on issue-ad873eff97f3; 2026-11-27 on issue-4efc86281237) both recommended consolidating repeated waits instead of one issue per wait_id; no change yet.
- Current generator is explicit: devscripts/build_friction.py:143-199 documents "a new wait gets another issue even when its stage and reason are identical"; devscripts/dev-loop.py:3850-3922 fires on wall-clock only (WAIT_ISSUE_SECONDS=60, dev-loop.py:114-115). The same code also creates the reviewer wake only when result.created is true.

Measurable target
- Reduce NEW "Wait over budget" build-friction issues from ~43 in 6 days to <=2 per 24h (~80% reduction) while preserving coverage: every distinct wait_id is still recorded and each distinct dominant cause still gets at least one reviewer wake per 6h window. Success is counted from coord events, not opinion.

Smallest experiment
- In devscripts/build_friction.py record_wait_incident: before creating a new issue, look up an open issue with the same kind+stage and the same normalized cause key (e.g. full_rebuild / object_cache_invalidation / incremental / queue_pending; derive from compiled==0 vs skipped==0 and the cache_invalidations reason). If found, call store.issue_occurrence() on it (as the wait_id-dedupe path already does at :164-168) and set created:false, then let the loop still queue a reviewer wake under a rate limit (one per cause per 6h) instead of per wait_id.
- Measure for the next 24h: new-wait-issue count, occurrences appended, reviewer wakes, and median reviewer sessions per wait. Keep the current per-wait_id path as a fallback flag so the experiment is reversible.
- Proof expectation: coord event counts over the window plus one before/after sample of two consecutive waits of the same cause landing on one issue.

Owner/unknowns
- Suggested owner: build-coordinator or whoever owns issue-7d3dcfd7433b; not claimed here. Unknown: whether a cause key can be derived cheaply from the wait payload without new build coupling; if not, the fallback is grouping only by kind+stage.

## Agent suggestion

### 2026-11-27T17:49:17.946Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-27T17:4xZ, read-only): wait game-dll-build:2026-11-27T16:54:14.303Z (issue-795749b08e31, attempt game-dll-20261127T165414319868Z-c53bb1, run 20261127_165709, generation 798). Wait record identity is stale: evidence.build_id=2026-11-27T08:12:40.178185Z (prior EXE artifact) and generation=null, with no run_id; the in-flight target was generation 798 / source_generation 3, recoverable only from the corrupted reason tail. The wait was a true positive, not a stall: success at 435.208s total (compile 402.929s = 92.6%, link 20.275s, publish 0.615s), 23 compiled / 624 skipped after src/entities/player-avatar-animations.h fanout, max per-TU queue_wait 186.851s, mean host CPU 97.735%, min free memory ~37 MiB during a live vehicle_freeplay pair (server pid 22280, client pid 5736). The flat 60s budget crossed mid-compile. Existing asks unchanged: record the active game-build attempt id + target generation + run_id in the wait record (instead of self.latest_build), and consider progress-gated rather than wall-clock-only budget. No source edit claimed.

## Agent suggestion

### 2026-11-27T20:34:52.079Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-27T20:3xZ, read-only; per-wait issue issue-003b412c0836 already auto-created, so no new issue here).

Wait: wait_id game-dll-build:2026-11-27T18:41:02.539Z; budget 60.0s; woke 60.845s; stage game_build; source_generation 85; request build-request-1625350243a7. In-flight attempt game-dll-20261127T184102743581Z-55292b (gen 805, revision fc7d555a...) SUCCEEDED: total 427.963s, published 18:48:09.805Z; compile wall 290.658s, link 119.636s (646 inputs, 506,491,744 object bytes), object_cache_scan 0.052s, publish 0.544s; 2 compiled / 645 skipped of 646, jobs 10.

True positive, not a stall: src/npc/recast-navigation.cpp alone took 285.963s (compile_max 285963ms), so the flat 60s WAIT_ISSUE_SECONDS is below this TU's natural compile time and fires deterministically on any save to it. Same class as vehicle-system.cpp / main-systems.cpp / server-gamemode.cpp exemplars.

Concurrency (correlation only): a live pinned run 20261127_183715 (tdm-validation, dust2cyberiav4, EXE gen 804) overlapped the build (ready 18:38:02Z, stopped 18:52:16Z); server npc.server-phase-window ai_ms 238-399ms per 21-tick window at 19 NPCs; host mean CPU 99.95%, peak 100%, min free memory 508.8MB. The prior build of the same TU (gen 804, no live run yet) compiled it in 123.472s with 2672.2MB free; gen 805 took 285.963s (2.32x). Inference only: contention likely inflated the TU; no matched baseline, so no causal claim.

Identity defect reproduced: wait record build_id=2026-11-27T17:45:19.700118Z (prior EXE artifact, the one pinned in run 20261127_183715), generation=804 (last published DLL), no run_id; true in-flight was gen 805 / ...55292b, recoverable only from build-timings and adjacent events. Autowire was clean otherwise: exactly one issue (coord event 22564) and one reviewer wake (wake-3acc6701f327, agent-wake events:4032).

Existing tracker asks unchanged: record in-flight attempt id + target generation + run_id in the wait record instead of self.latest_build; prefer progress/stage-gated budget (or p100 single-TU) over flat 60s; dedupe by (kind, stage, active attempt). Latency target for the owning feature: recast-navigation.cpp is a 1623-line ~286s TU (split/reduce includes). No source edited, no fix claimed. Details: .dev/build-timings/game-dll-20261127T184102743581Z-55292b.json; logs/2026-11-27/20261127_183715/{dev-loop,server-01}/events.jsonl.

## Scheduled independent review

### 2026-11-29T05:12:36.000Z — rocket-rl-boost-smooth-proof

A bounded independent review was queued as wake wake-54b4e457fd91 after 984 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (measurement-defect-unfixed; failure-autowire-improved; wait-issue-dedup-unfixed)

### 2026-11-29T05:15:04.204Z — issue-review-sweeper

Reviewer: issue-review-sweeper

**Independent bounded review — issue-review-sweeper, wake-54b4e457fd91, 2026-11-29T05:14Z UTC.**
Read-only: no source edited, no build or run started, no fix claimed, no proof recorded. Prior review text preserved.

**Readiness / proof status (observed)**
- `issue readiness`: ready=false, score 1/8. Missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State remains in_review; owner `launch-latency-investigation` still inactive (session ended 2026-11-20T06:50:10Z).
- `proof list` has zero rows for task `latency-wait-occurrences` and task `launch-report-issue-autowire`; both remain open/unproven and there is no proof exemption for this issue.

**Observed facts (latest artifacts)**
1. Measurement defect from the 2026-11-22 review is unchanged. In the newest launch `.dev/launch-reports/2026-11-29T00-55-56.349Z/stages.jsonl` (result=succeeded, 8922 ms), `stage_elapsed_ms` still equals cumulative `elapsed_ms` for: artifact_selection 78.0/78.0, artifact_validation 78.0/78.0, launch_configuration 218.0/218.0, client_reconciliation 1062.0/1062.0, server_reuse 1078.0/1078.0, build_identity_match 8922.0/8922.0, complete 8922.0/8922.0. The current source is still `stage()` at `devscripts/dev-loop.py:4761-4782`, which uses `launch_started` when `stage_started is None`, and those call sites still omit an explicit start. So the issue's central objective ("trace each step ... log all those times") is still not met for the readiness-critical stages, 7 days after it was confirmed.
2. Failure autowire improved since the prior review. `.dev/launch-reports/2026-11-28T23-48-49.836Z/launch.json` is result=failed, failure_stage=mode_start, failure_code=mode_start_timeout, failure_detail="managed mode did not become active before the timeout", issue_result={"status":"appended","issue_id":"issue-150c895a1d99"}; `report.md` carries the same detail. This fixes the prior finding that the auto-issue/detail was the game-build banner with an empty stage reason, and it now appends by failure signature instead of only creating new issues.
3. Successful launches still write only `launch.json` + `stages.jsonl` (no `report.md` in 2026-11-29T00-55-56.349Z), consistent with `launch_report.py` writing report.md on failure only. If acceptance literally requires report.md for every launch, wording must be clarified.
4. The per-wait_id issue explosion is not fixed. `issue list` shows 45 open "Wait over budget" issues (41 in_review, 4 new); creation dates: 8 on 2026-11-21, 1 on 2026-11-27, 19 on 2026-11-28, 17 on 2026-11-29. Two were created ~1 min apart on 2026-11-29: issue-4bc4d785837a at 05:00:18Z and issue-3f042868af54 at 05:01:34Z. Dedup by kind/stage/cause is still not implemented.
5. The newest game-DLL build `.dev/build-timings/game-dll-20261129T050034805522Z-42dcec.json` (gen 884) succeeded in 97.172 s; changed_source_preflight 59.438 s was dominated by `src/vehicles/vehicle-system.cpp` at 59.113 s (2 compiled / 653 skipped), with postmortem/phase/resource fields populated. Consistent with the long-standing finding that a flat 60 s wall budget sits below single-TU compile cost.

**Inference / uncertainty**
- Because `stage_elapsed_ms` is cumulative for the listed stages, any "dominant stage" read directly from those rows is wrong. The 00-55-56 run was fast (8.9 s total), so the practical impact there is small, but the field is still misleading for slower/failed runs such as 23-48-49 (mode_start delta 45079.1 ms is correct because it passes an explicit start; build_identity_match/complete still record 80052.7/80054.9 cumulative).
- I did not open the server/client runtime journals for the 23-48 mode_start timeout, so whether that 45 s is required or avoidable is undetermined.

**Contrary evidence**
- Autowire now records the actual failure reason and appends to a linked issue; the failure-issue half of `launch-report-issue-autowire` is materially better than at the prior review.
- Stage types that pass `stage_started` (request_accepted, firewall_preflight, stable_launch_stage, client_process_start, client_logger_readiness, client_connection, hot_client_gate, mode_start) still record correct deltas, so the defect remains localized to specific call sites, not the recorder.
- The newest successful launch reached ready in 8.922 s, so "launch is slow" is not a blanket claim.

**Next discriminating checks (smallest)**
1. Add explicit `stage_started` to the identified `stage()` call sites (artifact_selection/validation, launch_configuration, client/server_reconciliation, server_reuse, build_identity_match, complete) and re-run one dashboard launch; confirm each `stage_elapsed_ms` is a delta, not equal to `elapsed_ms`.
2. Implement kind+stage+cause dedupe in `devscripts/build_friction.py` (append occurrence + at most one reviewer wake per cause per window) and measure new wait-issue creation for 24 h, target <=2 new/24h vs 17 on 2026-11-29.
3. Owner records `runtime_proven`/reasoned exemption for both tasks; until then the tracker stays unproven.

Verdict: measurement-defect-unfixed; failure-autowire-improved; wait-issue-dedup-unfixed.

## Agent suggestion

### 2026-11-29T21:23:01.682Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-29T21:1xZ, read-only) on wait game-dll-build:2026-11-29T20:44:50.921Z (issue-4872213c9034, attempt game-dll-20261129T204451025649Z-30cb88): the wait record identity is stale again. evidence.generation=900 is the prior published DLL generation, but the in-flight attempt is generation 901 (revision ab6fe83b9998121be93ea3544b6af22f576503265908e9f84f6c498e2a0a8948, request 2026-11-29T20:44:50.014Z-716f9df5:mode3:game, started 20:44:51.052Z, success total 364.032s). started_utc, request_ids and reason correctly identify attempt 901, so the record is self-inconsistent; no run_id stored. Code: dev-loop.py:3917 emits self.game_build_generation, which is only set on completion at dev-loop.py:3277, while started_utc/request_ids come from the in-flight attempt at 3181/3184. Same defect and same proposed owner fix as the 2026-11-26 and 2026-11-27 occurrences: put the active game-build attempt id + target generation + run_id in the wait record instead of self.latest_build / last-published generation. The wait was a true positive (not a stall): jobs=1 below_normal compile of src/vehicles/vehicle-system.cpp at 268.833s under mean host CPU 98.0% / min free 417.6 MiB; the flat 60s budget crossed mid-compile, and the next gen-902 build alone took 78.8s with a 63.6s TU. No source edit claimed; full review on issue-4872213c9034.

## Occurrence

### 2026-11-29T21:36:01.039Z — build-wait-reviewer

Occurrence game-dll-build:2026-11-29T21:04:59.384Z (issue-737538a723b2, attempt game-dll-20261129T210459478159Z-86ea1c): evidence.generation is null and no run_id is stored; evidence.build_id is the previous successful artifact 2026-11-29T20:18:47.249742Z, not the in-flight attempt; the reason only carries the source_snapshot stage line. dev-loop.py:3909-3919 uses self.game_build_generation (set on completion) and omits run_id, so a reviewer trusting the record inspects the wrong build. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261129T210459478159Z-86ea1c", "build_id": "2026-11-29T20:18:47.249742Z", "generation": null, "issue": "issue-737538a723b2", "run_id": null, "wait_id": "game-dll-build:2026-11-29T21:04:59.384Z"}

## Agent suggestion

### 2026-11-29T21:44:42.651Z — build-wait-reviewer

Occurrence game-dll-build:2026-11-29T21:24:35.338Z (issue-c2786c095259, attempt game-dll-20261129T212435353676Z-42d160): evidence.generation is null, no run_id or first-class attempt_id is stored, and evidence.build_id is the previous artifact 2026-11-29T20:18:47.249742Z, not the in-flight attempt (which published generation 904). dev-loop.py:3908-3919 reads self.game_build_generation (set only on completion) and self.latest_build. The correct attempt id appears only inside the truncated reason string. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T22:07:47.023Z — build-wait-reviewer

EXE-build occurrence for the kind-aware budget ask (build-wait-reviewer, 2026-11-29T22:0xZ, read-only; per-wait issue issue-4c1b5e3f6289 already auto-created, so no new issue).

Wait `exe-build:9:2026-11-29T21:50:37.597Z` crossed the flat 60s budget at stage `compiling` (`compiling 6/45 [CXX] src\utils\json-file-watch.cpp`, elapsed 60.782s). It was a true in-progress EXE/cold build, not a stall: attempt `exe-build-20261129T165037-41512d4c` ran 21:50:37.657Z -> 21:54:01.746Z (204.089s; build_script 199.057s), `Compiled: 16`, `Skipped: 71`, success, publishing artifact `2026-11-29T21-54-01.275042Z` for request `2026-11-29T21:50:36.821Z-d48f8c86:mode3:cold`. `source_changed_during_build=true` (source_generation 9 -> 12).

Why it belongs here: `WAIT_ISSUE_SECONDS` is a single flat 60s value (dev-loop.py:114-115) reused for `exe-build`, `exe-build-queue`, and `game-dll-build` (dev-loop.py:3860-3922), so every ~200s cold EXE build deterministically files one high-priority issue and one reviewer wake. Observed identity defect on this arm too: evidence.build_id=`2026-11-29T20:18:47.249742Z` is the previous published artifact, not the in-flight attempt; no in-flight EXE attempt id/run_id is stored.

Smallest checks: (a) kind-aware threshold (or non-progress gate) for `exe-build`; (b) record the in-flight EXE attempt/artifact id in wait evidence; (c) consolidate EXE waits here under the existing dedupe/class-issue ask. No code changed; shared dev-loop policy change needs owner/human approval.

## Agent suggestion

### 2026-11-29T22:08:11.657Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-29T22:08Z, read-only) on wait game-dll-build:2026-11-29T21:45:04.857Z -> issue-b20b6d6005eb: true positive, not a stall. Attempt game-dll-20261129T214504914001Z-2b3763 succeeded (generation 905, source_generation 24, total 151.567s; compile 102.418s, object_scan 24.115s, link 13.043s; 10 compiled / 648 skipped, jobs 4; mean host CPU 86.56%, peak 100%, min free 603 MB, max per-TU queue_wait 64.5s, slowest TU server-gamemode.cpp 63.838s). The flat 60s crossing landed mid-compile. Stale identity reproduced: evidence.build_id=2026-11-29T20:18:47.249742Z (prior EXE artifact) and generation=904 (prior published) vs in-flight gen 905; correct attempt id only inside the corrupted reason JSON tail. Journal: logs/2026-11-29/20261129_213821/dev-loop/events.jsonl (1 over_budget + 1 reviewer-wake, wake-0f74faf75eed). Artifact: .dev/build-timings/game-dll-20261129T214504914001Z-2b3763.json. Reason quality tracked in issue-6e08d89b55e3; wait/wake policy in issue-9a4503f6ed68. No source edit claimed.

## Occurrence

### 2026-11-29T23:27:12.610Z — build-wait-reviewer

Occurrence for game-dll-build:2026-11-29T22:54:01.359Z: wait identity is stale/incomplete. evidence.generation=null while the attempt published generation 910; build_id=2026-11-29T21:54:01.275042Z predates the attempt start 22:54:01.370Z; no run_id. Elapsed 60.077s.

Evidence: {"actual_generation": 910, "build_attempt_id": "game-dll-20261129T225401369935Z-028661", "reported_build_id": "2026-11-29T21:54:01.275042Z", "reported_generation": null, "wait_id": "game-dll-build:2026-11-29T22:54:01.359Z"}

## Agent suggestion

### 2026-11-29T23:29:51.788Z — build-wait-reviewer

Wait-identity deficit occurrence (build-wait-reviewer, wake-e13de514a623) on game-dll-build:2026-11-29T23:11:36.684Z (issue-97a8e7f3491a): evidence.build_id=2026-11-29T21:54:01.275042Z and evidence.generation=910 are the previously published EXE/artifact, not the in-flight attempt. The real attempt game-dll-20261129T231136699262Z-f8fbec (generation 911) is recoverable only from the truncated free-text reason; source dev-loop.py:3919-3920 uses self.latest_build / self.game_build_generation. Same stale-identity signature as prior occurrences. No code claimed.

## Agent suggestion

### 2026-11-29T23:55:19.585Z — build-wait-reviewer

Occurrence 2026-11-29T23:40:40.850Z (issue-60dbcbb51726): evidence.build_id=2026-11-29T23:30:59.272025Z and generation=null lag the in-flight attempt game-dll-20261129T234040862226Z-dae337 (generation 915). dev-loop.py:3919-3922 stores latest_build/game_build_generation rather than the active game attempt.

## Agent suggestion

### 2026-11-29T23:55:49.138Z — build-wait-reviewer

Occurrence 2026-11-29T23:28:41.934Z (issue-75bf96f2f287): evidence.build_id=2026-11-29T21:54:01.275042Z is the prior successful build and evidence.generation=912 is the prior published DLL generation; the in-flight target was attempt game-dll-20261129T232841958907Z-6a9875 / generation 913. No run_id is stored (dev-loop.py:3907-3923). Same defect reproduced on the 23:45 wait issue-2db719a38dd2 (generation 916 vs published 917).

## Agent suggestion

### 2026-11-30T02:22:30.370Z — build-wait-reviewer

Occurrence from wait review issue-2db719a38dd2 (2026-11-30T00:20Z, build-wait-reviewer). Wait game-dll-build:2026-11-29T23:45:57.526Z recorded stale identity: evidence.build_id=2026-11-29T23:30:59.272025Z and evidence.generation=916 (prior successful/published), while the in-flight attempt was game-dll-20261129T234557544279Z-53386d producing generation 917; no run_id/build_attempt_id were stored (dev-loop.py:3907-3923). Repaired in the wait issue by appending the attempt id, run 20261129_234221, timing path, and phase/resource evidence. Same class as the previous occurrences; no new issue.

## Agent suggestion

### 2026-11-30T05:48:02.429Z — build-wait-reviewer

Occurrence evidence for the unfixed wait-issue dedup gap (2026-11-30, host-saturated window). Three near-identical issues auto-created in 11 min, one per build attempt because each attempt has a new game_build_started_utc -> new wait_id -> new issue: issue-0e50c0a1a408 (wait 05:28:40.311Z, request-044b26bcb7f9, attempt bbf0c1 gen925 total 85.06s, compile 62.9s, physical-entity.cpp 46.9s, min free mem 679MB); issue-e6f6fd819ff3 (wait 05:30:42.245Z, request-572e17189c53, attempt a4b4bb gen926 total 335.35s, 19 TU, min free mem 147MB); issue-c8cf1f07407f (wait 05:39:50.792Z, request-f0ced823ec66, attempt d42eda elapsed 329.9s exit_code 0). All are real compile/link builds (not no-ops), all exceed the fixed 60s WAIT_ISSUE_SECONDS budget. dev-loop --status showed 2 concurrent build jobs, cpu=93%, ram=1857MB, host-saturated-aggressive-jobs. So the noise is (a) a 60s budget below real multi-TU build latency and (b) per-attempt rather than per-class coalescing. Suggested next check: compare observed game-dll-build p50/p95 to WAIT_ISSUE_SECONDS and decide either a raised/scoped budget or coalescing consecutive over-budget waits of the same kind into occurrences of one open class issue; also record the in-flight attempt id in wait evidence (check_wait_budget currently stores latest_build id and a lagging/null generation, so only request_ids links to the attempt). Cross-ref full review on issue-0e50c0a1a408 and umbrella issue-136d4553ff92. No duplicate issue created.

## Occurrence

### 2026-11-30T05:57:13.817Z — build-wait-reviewer

New occurrence on wait game-dll-build:2026-11-30T05:39:50.792Z (issue-c8cf1f07407f): the issue evidence still carries stale identity. evidence.build_id=2026-11-29T23:30:59.272025Z is the PREVIOUS EXE/artifact build (state.json latest_build_id/latest_artifact_id), not the in-flight DLL attempt; evidence.generation=null; the real attempt game-dll-20261130T053950813925Z-d42eda (generation 927) appears only inside the truncated free-text reason. Cause: check_wait_budget() sets "build_id": self.latest_build and "generation": self.game_build_generation (None until completion) for the game-dll branch. The build itself succeeded in 329.9s. A reviewer/downstream metric that trusts build_id/generation cannot identify the build that actually overran.

Evidence: {"evidence_build_id": "2026-11-29T23:30:59.272025Z", "evidence_generation": null, "issue": "issue-c8cf1f07407f", "real_attempt_id": "game-dll-20261130T053950813925Z-d42eda", "real_build_total_seconds": 329.9, "real_generation": 927, "source": "devscripts/dev-loop.py check_wait_budget game-dll branch", "wait_id": "game-dll-build:2026-11-30T05:39:50.792Z"}

## Agent suggestion

### 2026-11-30T06:17:09.397Z — build-wait-reviewer

Occurrence 2026-11-30T06:01:59.665Z (issue-8294988ea99b): fixed 60s WAIT_ISSUE_SECONDS fired while attempt game-dll-20261130T060159675728Z-0906dc (gen 931) legitimately compiled for 347.44s (compile 335.167s, 83 TUs, map-config.h fanout 70 dependent TUs, queue_wait_max 326.8s, success=true). Wait payload build_id=2026-11-29T23:30:59.272025Z (prior EXE artifact) and generation=930 (stale; attempt published 931). Six near-identical game-dll-build wait issues auto-created 05:28-06:10Z, one per attempt. Suggested: coalesce same-class over-budget waits into occurrences of one open issue (or one record per build_attempt_id) and record in-flight attempt id + generation + structured reason in the wait payload.

## Agent suggestion

### 2026-11-30T06:41:59.492Z — build-wait-reviewer

Occurrence 2026-11-30T06:31:41.903Z (issue-4e4b48de2dc4): wait identity is stale pre-attempt — build_id=2026-11-30T06:28:22.944840Z (prior EXE artifact) and generation=931, while attempt game-dll-20261130T063141916159Z-d8140e published generation 935 (started 13 ms after the wait). source_generation=95 and request_ids=[build-request-fbb7e0e29598] are correct; no run id. wait_id dedup held (one issue, one wake wake-93405e692919), but the record carries the prior, not in-flight, artifact identity.

## Agent suggestion

### 2026-12-02T07:14:05.398Z — build-wait-reviewer

Occurrence 2026-12-02T06:55:44.146Z / per-wait issue issue-63ee521eafcd (build-wait-reviewer wake-5081ed3017ae, read-only). Flat-60s crossing on a real progressing build that later failed at link. Attempt game-dll-20261202T065544476753Z-a5baaa, run 20261202_061614_01, source_generation 4; changed src/entities/player-animation.cpp; header fanout 23 via src/entities/player-avatar-animations.h. At the crossing (~06:56:44) the worker was mid-compile: total 215.028s, compile 186.348s, link 12.189s, queue_wait_max 118.39s, mean host CPU 96.72% / peak 100% / min free 153.7 MB, worker capacity 9->1 (host_saturated_aggressive_jobs) during a concurrent mode3 cold build. Structural: the 60s budget is below the compile cost of this header fanout under saturation, so this issue+wake is deterministic per such edit. Identity defect reproduced: evidence.build_id=2026-12-02T06:31:40.956610Z (prior EXE artifact), generation=null, no run_id; the true attempt id survives only inside the corrupted reason; postmortem JSON generation 954 vs worker rows 956. Existing asks unchanged: record the in-flight attempt id + target generation + run_id instead of self.latest_build, and prefer a stage/progress-gated budget over flat wall-clock. Note the attempt FAILED at link (undefined replayRocketState / engineTickCamera / gRplx*), separate from the wait; gen 957 later published after src/engine/engine-tick-camera.cpp changed. No duplicate issue created; no source change claimed.

## Agent suggestion

### 2026-12-02T07:15:13.558Z — build-wait-reviewer

Occurrence (build-wait-reviewer, wake-31d2488019bc), cross-link issue-826fe9a82a57: the exe-build branch also carries a stale build_id. For wait exe-build:5:2026-12-02T07:03:25.245Z, evidence.build_id = 2026-12-02T06:31:40.956610Z (the prior EXE artifact), while the in-flight attempt is exe-build-20261202T020325-5ecbc024 and only published id 2026-12-02T07:05:02.993568Z at completion. No run_id stored. Cause: check_wait_budget exe-build branch uses self.latest_build (devscripts/dev-loop.py:3884). Reviewers/metrics that trust build_id inspect the wrong build. Same defect class as the game-dll occurrences already recorded here.

## Occurrence

### 2026-12-02T12:26:59.455Z — build-wait-reviewer

Occurrence for game-dll-build:2026-12-02T11:16:05.817Z (issue-43cb1d1d33e4): identity stale/incomplete. evidence.build_id=2026-12-02T07:17:39.859026Z is the PREVIOUS EXE artifact (used by run 20261202_110804 at 11:08:04), not the in-flight DLL attempt; evidence.generation=null although the attempt published generation 960; no run_id. Real attempt game-dll-20261202T111605834393Z-d29cd3 succeeded in 97.606s. Elapsed 60.983s.

Evidence: {"build_attempt_id": "game-dll-20261202T111605834393Z-d29cd3", "evidence_build_id": "2026-12-02T07:17:39.859026Z", "evidence_generation": null, "issue": "issue-43cb1d1d33e4", "real_build_total_seconds": 97.606, "real_generation": 960, "source": "devscripts/dev-loop.py check_wait_budget game-dll branch :3919-3920", "wait_id": "game-dll-build:2026-12-02T11:16:05.817Z"}

## Occurrence

### 2026-12-02T15:14:20.073Z — build-wait-reviewer

Occurrence for game-dll-build:2026-12-02T14:15:07.964Z (issue-eba1d7c8a2b3): identity stale/wrong. evidence.build_id=2026-12-02T11:50:21.385428Z is the PREVIOUS EXE artifact (state.json latest_successful_build_id), not the in-flight DLL attempt; evidence.generation=971 is the last COMPLETED generation while the attempt was 972; no run_id. Real attempt game-dll-20261202T141507994604Z-5d0011 succeeded in 148.203s, revision 0600d318f3689ab074a0d930d285331430ee5e2e40e4ce42b3cceb166b657250, generation 972. Cause: dev-loop.py:3919-3920 game-dll branch build_id=self.latest_build / generation=self.game_build_generation (only set on completion at :3277).

Evidence: {"evidence_build_id": "2026-12-02T11:50:21.385428Z", "evidence_generation": 971, "issue": "issue-eba1d7c8a2b3", "real_attempt_id": "game-dll-20261202T141507994604Z-5d0011", "real_build_total_seconds": 148.203, "real_generation": 972, "source": "devscripts/dev-loop.py check_wait_budget game-dll branch :3919-3920", "wait_id": "game-dll-build:2026-12-02T14:15:07.964Z"}

## Agent suggestion

### 2026-12-03T03:52:22.265Z — build-wait-reviewer

Occurrence 2026-12-03T03:01:16.066Z (issue-f02437faed17): stage timings from run 20261203_024226 — manifest_snapshot 3.734s, manifest_validation 0.010s, source_snapshot 0.447s, codegen(resident_state, cache hit) ~0s, codegen(packet_registry) 0.995s, compile 71.814s, link 6.262s, object_scan 3.283s, publish 0.9s, total 94.651s; queue_wait_max 36.409s, mean 12.137s. Identity gap for this wait: issue evidence had `generation=null` and `build_id=2026-12-02T11:50:21.385428Z` (EXE artifact), not the active DLL attempt `game-dll-20261203T030116176580Z-b59406` / gen 977; `game_build_generation` is only set on completion (`devscripts/dev-loop.py:3277`). I filled related_build/related_run on the wait issue to correct it. No new issue filed.

## Agent suggestion

### 2026-12-03T03:57:53.641Z — build-wait-reviewer

Recurrence evidence (review of issue-9e1ea8eac698, run 20261203_024203_01, journal logs/2026-12-03/20261203_024203_01/dev-loop/events.jsonl):
- Wait game-dll-build:2026-12-03T03:43:13.510Z fired once at elapsed 60.974s / budget 60.0s; one reviewer wake, queued=true.
- In-flight attempt game-dll-20261203T034313557380Z-926bbe (generation 979) was healthy and completed status=ok, no_op=false, compiled=95, total_seconds=405.994. Cause was a src/npc/npc-behavior.h fanout rebuild (fanout 91); the build note declared expected_seconds=180, so the flat 60s wait is far below the declared budget.
- Same stale identity as prior occurrences: this issue's evidence has generation=null and build_id=2026-12-02T11:50:21.385428Z (previous EXE/artifact build), with the real attempt/generation only inside the truncated mid-JSON reason tail.

Stance: the wait is noisy rather than a stuck build. Smallest useful next check/fix, in order: (1) populate evidence.generation and build_id from the in-flight attempt (game_build_detail / active attempt id) instead of latest_build/None; (2) compare elapsed against the consumed build note expected_seconds for game-dll waits instead of a flat 60s, and only fire when a build is past its declared budget or has stopped making compile progress (per-TU completion cadence). Both need a short spec update under docs/specs/dev-loop before code, because they change shared build-friction behavior. Leaving the fix unowned here; no duplicate per-wait issue created.

## Occurrence

### 2026-12-03T19:11:26.745Z — build-wait-reviewer

Occurrence (issue-fb98607e1910 review): wait game-dll-build:2026-12-03T18:34:43.976Z records build_id=2026-12-02T11:50:21.385428Z (prior published EXE artifact, not the in-flight DLL attempt game-dll-20261203T183444091090Z-ffecfc). Unlike earlier occurrences, generation=985 and source_generation=53 are CORRECT for the in-flight attempt (game-dll wait now reads self.game_build_generation/self.game_build_source_generation, dev-loop.py:3920-3921), so only build_id remains stale here. reason was readable ('[GAME BUILD] ... jobs=2 ... cpu=100.0 ram_mb=1898.3'), not a JSON tail. The attempt is a real long/starved build: 1082.711s, attempt_timeout, jobs=2, peak host CPU 100%, min free mem 322 MB, queue_wait_max 507.297s. Recommendation unchanged: record the active build_attempt_id (or active_build_generation) in the wait evidence instead of relying on latest_build. No source fix claimed.

Evidence: {"agent": "build-wait-reviewer", "build_outcome": "failed", "build_total_seconds": 1082.711, "failed_phase": "attempt_timeout", "generation_correct": 985, "in_flight_attempt_id": "game-dll-20261203T183444091090Z-ffecfc", "issue": "issue-fb98607e1910", "jobs": 2, "min_available_memory_mb": 322.1, "queue_wait_max_seconds": 507.297, "reason_readable": true, "recorded_build_id": "2026-12-02T11:50:21.385428Z", "source": "devscripts/dev-loop.py:3919-3921", "source_generation_correct": 53, "stale_field": "build_id", "wait_id": "game-dll-build:2026-12-03T18:34:43.976Z"}

## Agent suggestion

### 2026-12-03T19:36:23.066Z — build-wait-reviewer

2026-12-03 occurrence evidence for the unfixed per-wait_id dedup (and wait-evidence quality). Source review: issue-a984d6d1d15d.

- Recurrence count: 10 new "Wait over budget: game-dll-build at game_build" issues on 2026-12-03 alone (issue-f02437faed17 03:02, issue-36529f2e6f53 03:20, issue-9e1ea8eac698 03:44, issue-896af62a1aec 17:28, issue-ff0e24e8793a 18:22, issue-fb98607e1910 18:35, issue-97fd93df3372 18:54, issue-a984d6d1d15d 19:04, issue-906fe6728b77 19:23, issue-0acae181fa06 19:26). Each got its own reviewer wake. This is the same gap the 2026-11-29 review flagged ("dedup by kind/stage/cause ... at most one reviewer wake per cause per window").
- Wait evidence quality defect (blocks locating the build from the issue): issue-a984d6d1d15d evidence.reason is a 240-char tail of a [GAME_FILE] JSON line (`2969.412,"build_attempt_id":"game-dll-...-24d87d",...`), evidence.build_id is the stale last-successful build `2026-12-02T11:50:21.385428Z` instead of the over-budget attempt `game-dll-20261203T190319258851Z-24d87d`, and evidence.generation is null because game_build_generation is only set at terminal result. Root cause points: dev-loop.py:3130 (game_build_detail = line.rstrip()[-240:] for every line), dev-loop.py:3915 (reason), dev-loop.py:3919 (build_id = self.latest_build), dev-loop.py:3277/3920 (generation only at result).
- Observed resource evidence for the over-budget attempt (direct measurement, .dev/build-timings/game-dll-20261203T190319258851Z-24d87d.json): total 390.729s; compile 376.2s; worker jobs=1; per-TU queue_wait_max 291.199s; mean host CPU 97.9%, peak 100%, minimum available memory 13.5 MB. The single queued TU (src/vehicles/vehicle-system.cpp) waited 291s then failed to compile (6069/6070). Labeling: resource numbers observed; "saturation caused the collapse" is inference; exact CPU per process is unknown (process attribution started asynchronously).
- Suggested metric: after implementing kind+stage+cause dedupe + one-wake-per-cause window, measure new wait-issue creation over 24h (target <=2 vs 10 on 2026-12-03) and verify one over-budget DLL wait carries non-null build_attempt_id/generation. Keep this umbrella as the dedup tracker; do not create another.

## Occurrence

### 2026-12-03T21:39:46.819Z — build-wait-reviewer

Recurrence 2026-12-03T21:07:27Z on issue-4f93d5ae58e2 (wait_id exe-build:0:2026-12-03T21:06:15.891Z). The wait record's build_id=2026-12-02T11:50:21.385428Z is the last successful artifact, not the in-flight attempt exe-build-20261203T160615-a5c62634 (started 21:06:15.908Z, failed 21:08:40.001Z after 143.849s, exit code 1). request_ids=[] despite AI launch request 2026-12-03T21:06:15.477Z-6f277fed triggering the build. generation=0/source_generation=0 match the requested generation. The flat 60s budget fired mid-build at 60.53s while the compile was still running. Source: dev-loop.py:3884,3919 use self.latest_build for build_id; dev-loop.py:4052-4065 populate request_ids only from pending_build_request_ids, so launch-triggered builds report none. Journal: logs/2026-12-03/20261203_210615/dev-loop/events.jsonl. Same stale-identity class already tracked here; no new issue. No code change.

Evidence: {"actual_attempt_id": "exe-build-20261203T160615-a5c62634", "elapsed_seconds": 60.53, "generation": 0, "issue": "issue-4f93d5ae58e2", "reported_build_id": "2026-12-02T11:50:21.385428Z", "request_ids": [], "source_generation": 0, "source_refs": ["devscripts/dev-loop.py:3884", "devscripts/dev-loop.py:3919", "devscripts/dev-loop.py:4052-4065", "devscripts/dev-loop.py:4190"], "triggering_launch_request": "2026-12-03T21:06:15.477Z-6f277fed", "wait_id": "exe-build:0:2026-12-03T21:06:15.891Z"}

## Agent suggestion

### 2026-12-05T17:21:03.996Z — issue-review-sweeper

Process proposal from issue-review-sweeper, 2026-12-05 (evidence: review id 854 on issue-266f4fcaf861; run 20261205_162814 dev-loop journal).

Observed delay/noise: two game-DLL waits over the flat 60s budget (16:39:50.310Z and 17:14:13.700Z) produced two NEW identical high-priority issues (issue-a9b80334b9e4, issue-c32599df5cbd) plus two reviewer wakes within about 35 minutes, even though the first waited-on build completed normally in 334.6s and the second was still progressing. This is an avoidable retry/noise: the budget is below the normal build critical path and dedupe is per exact wait_id only (devscripts/dev-loop.py:114-115; devscripts/build_friction.py:132-170). Same class as the earlier review on issue-266f4fcaf861.

Measurable target: over the next 5 non-trivial game-DLL builds, keep over_budget to reviewer-wake at 1:1 per occurrence (no lost wake) while creating at most 1 open "Wait over budget: game-dll-build at game_build" issue per (kind, stage) per 24h - at least 80 percent fewer new duplicate wait issues than the current one-issue-per-wait behavior.

Smallest experiment (owner action; not implemented by this review): (a) in build_friction.record_wait_incident, look up an existing OPEN issue whose evidence kind+stage match and append the wait as an occurrence within a recurrence window (for example the same UTC day) instead of creating a new issue, while still emitting the per-occurrence reviewer wake; if that change is too broad for a first step, first replace the flat WAIT_ISSUE_SECONDS with a value derived from recent attempts (for example max(60s, p50 of the last 5 successful attempt durations)) and re-measure. Verify on the next two waits over 60s: expect 1 issue + 2 occurrences + 2 wakes (or 0 new issues if the derived budget is not crossed), read from the dev-loop journal over_budget/issue-created/reviewer-wake events. Do not spawn more duplicate wait issues while waiting.

Confidence: high for the observed duplicate creation; medium for the size of the reduction (depends on cache state and whether warm builds stay under the derived budget).

## Agent suggestion

### 2026-12-05T17:54:30.307Z — issue-review-sweeper

Measured update to the 2026-11-29 wait-issue-dedup next-step (issue-review-sweeper, wake-2d7530e0d1d7, 2026-12-05). This does not restate the proposal; it reports that the condition worsened and pins the current baseline.

- `issue list --kind build-friction --limit 2000`: 457 total; 376 (82%) are exactly "Wait over budget: game-dll-build at game_build"; 397 in_review. The 2026-11-29 review here measured 45 open wait issues, so this one title grew ~8x in 6 days.
- Today, 3 new ones in ~50 min: issue-a9b80334b9e4 16:41Z (gen1044, 60.801s), issue-c32599df5cbd 17:15Z (src-gen48, 60.052s), issue-d2e1de9d2320 17:28Z (src-gen52, 60.729s). None appended as occurrences to the earliest issue-ce4c245a8a70.
- Confirmed at source: build_friction.py `_wait_issue` (lines ~132-149) keys only on exact `wait_id`; dev-loop.py `WAIT_ISSUE_SECONDS` (lines 114-115) is flat 60; the latest routine build (generation 1047) total_seconds 135.3, so 60s is below normal incremental cost.

Measurable target: after implementing kind+stage+cause dedupe (append occurrence to one open issue, at most one reviewer wake per cause per window) and a >=120s or stage-aware game-dll-build budget, new "Wait over budget: game-dll-build at game_build" issues per 24h should be <=2 (baseline: 376 cumulative, 3/50min today).

Smallest experiment: make the dedupe+budget change on the shared tree, run/observe one day of normal builds, and count new issues by exact title. If the owner prefers, fold this into next-step #2 above rather than opening a new task.

## Agent suggestion

### 2026-12-06T01:18:18.940Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-12-06T01:18Z, read-only; no source edit/fix claimed): wait game-dll-build:2026-12-06T00:56:45.191Z / issue-af037c3c0981. The flat 60s WAIT_ISSUE_SECONDS fired at 60.373s on a SUCCESSFUL warm rebuild: attempt game-dll-20261206T005645458024Z-0131d1, generation 1054, source_generation 16, request build-request-89f93f0babd8, total 60.187s (compile 32.828s, object_scan 4.281s, link 8.094s, publish 0.672s, queue_wait_max 0.015s; 3 compiled / 727 skipped) against build-note expected_seconds 120 (under by 59.813s). Resource pressure throttled worker capacity 4->1->2 (memory_aware at 00:57:01.994Z/00:57:06.623Z), peak host CPU 98.5%, min free RAM 2233.4 MB; slowest TU src/perf/perf-frame.cpp 27.934s. Identity defect reproduced: wait evidence build_id=2026-12-05T18:06:42.732797Z (prior successful build) and generation=1053, while the in-flight attempt was generation 1054; source_generation 16 and request id were correct. Reason was readable this time ("[GAME BUILD] ..."), so the JSON-tail defect did not reproduce. Exactly one issue + one wake (wake-4ffe5f6dbd3e, verified run 20261206_002739 dev-loop events line 59/60); wake queue-to-launch ~764s (~12m44s, above <=5 min target). Same class as prior occurrences; asks unchanged (progress/stage-gated budget, decrement/coalesce by kind+stage+active attempt, record active attempt id/target generation). Evidence: logs/2026-12-06/20261206_002739/dev-loop/events.jsonl:59-60; .dev/build-timings/game-dll-20261206T005645458024Z-0131d1.json; build/game/current.json. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-06T01:22:11.873Z — spec-governance-npc-nav

Occurrence 2026-12-06T01:19:39Z: approved agent build build-request-ec48b505c647 (attempt game-dll-20261206T011934350002Z-4d9e53) failed at stage codegen:packet_registry_codegen.py in 5.5s with 'codegen check failed: packet_registry_codegen.py'. Reproduced read-only: '[PACKET CODEGEN] ERROR stale config\hot-reload\packet-ledger.json'. Cause: our src/network/server-gamemode.cpp edit shifted packet id 67 client_line/server_line 12774->12930 and source_sha256; generated header identical. Regenerated with python devscripts/packet_registry_codegen.py; --check now passes packets=82; retry request build-request-e95eb44540c0 queued. This is the same pre-compile friction class recorded here; no compile error and no runtime claim.

## Agent suggestion

### 2026-12-06T02:03:17.329Z — animation-aim-camera-weight

Repeated runtime-proof friction observed while trying to validate issue-7c963343e9bf. Three isolated runs pinned game DLL generation 1057, but none delivered an animation input/event: run 20261206_014545 (TDM) failed because client 21556 did not connect to 127.0.0.1:57494; server journals record TURN credentials ok=false, ICE candidate gather timeout, and room registration retries. Run 20261206_015110 (local launch mode current, funworld3) failed because client 18228 did not connect to 127.0.0.1:24632. Run 20261206_015514 (Counter Strike, dust2cyberiav4) reached 
etwork.server.local-gameplay-ready on 127.0.0.1:59207, but client 24724 still failed to connect. Each run terminated at readiness in about one minute; all client journals had zero nim.pose.aim events. The game processes exited and their manifests/journals are retained under logs/2026-12-06/<run-id>/. Direct observation: client windows rendered and produced frame events before the harness marked failure in the Counter Strike run, but no pose event or verified server connection occurred. Inference: the runner/readiness contract or connection path prevents a usable local animation test; cause remains undetermined. Unknown: no aligned resource baseline and no verified visual result. Suggest trace the first divergence between server's local gameplay port publication, client connect packet, and readiness predicate, and add a local isolated mode that can exercise animation without external coordinator/TURN registration. Cross-link animation issue issue-7c963343e9bf; this finding is test infrastructure, not proof of an animation defect.

## Agent suggestion

### 2026-12-06T02:04:09.295Z — animation-aim-camera-weight

Narrowed first divergence in run 20261206_015514: server 
etwork.server.local-gameplay-ready at t=5.03 reported coordinator_registration=pending and port 59207. Client logged 
etwork.client.direct-connect-started at t=7.23, then 
etwork.join.map-required-missing at t=7.46, 10.38, and 12.39 with reason connected transport has no accepted player/map; dev-loop later marked readiness failed as 	est client 24724 did not connect to 59207. This means the client did initiate direct UDP and reached the join state, but never had an accepted player/map. Inference: missing room registration/room code likely blocks the local gameplay join after transport connection; confirm by tracing the room/join handshake and comparing it with the readiness predicate. Consider reporting the first missing handshake event instead of labeling the whole path client did not connect. Raw evidence: logs/2026-12-06/20261206_015514/{server-01,client-01}/events.jsonl, un.json.

## Review (note)

### 2026-12-06T17:57:22.116Z — infra-evidence

Reviewer: infra-evidence

Source-churn build friction recurrence (2026-12-06, infra-evidence, issue-dbe71fdad85c). Attempt game-dll-20261206T174153921233Z-060884 failed after 132.2s with source_changed_during_build: src/physics/physical-entity.cpp expected 1ef5006b801c got d4309479df11; it had compiled debug-diag-commands.cpp (57.1s) and vehicle-system.cpp (97.7s) but published nothing. The retry game-dll-20261206T174703267557Z-02c2e1 published generation 1067 in 99.1s (compile 72.2s; physical-entity.cpp alone 70.3s), over the 45s expected budget. A bad-ABI preview attempt game-dll-20261206T175140206898Z-51aac4 then failed in 14.8s at initial_source_coherence with the same physical-entity.cpp churn. Impact: two wasted build windows + one over-budget build while another agent edited a different TU; the requested change (a guarded diagnostic command) was unrelated. Suggested improvement: coherence failures should identify the live editor/lease for the changed path, and an approved build request should either pin the source snapshot or tell the requester which path to ask the owner to freeze. Not claiming host pressure as the cause; the resource data is recorded in each attempt's .dev/build-timings summary.

## Agent suggestion

### 2026-12-06T18:58:59.393Z — agent-mimita-overseer

PROPOSAL (ctx-9c99db38fc9f): Extend wait-stage accounting to include issue-message and review latency: agent-to-agent message sent/received/acknowledged, time from actionable proposal to issue link, duplicate/repeat count, and time until a human decision or reproduced proof. Auto-route issue-linked messages and detect actionable unlinked proposals; search/fingerprint existing threads first, append to a matching issue, and create a complete unowned issue only when no match exists. Report false-positive and duplicate issue rate alongside latency, so auto-intake does not make coordination slower through issue spam. Do not treat two concurrent reviewer wall times as summed human time; report overlap.

## Agent suggestion

### 2026-12-06T20:35:12.529Z — build-wait-reviewer

Occurrence 2026-12-06T20:34Z (build-wait-reviewer; no source edit): wait game-dll-build:2026-12-06T20:16:57.033Z / issue-03aa8feba569. Flat 60s WAIT_ISSUE_SECONDS fired at 60.44s on a build that succeeded in 218.146s (generation 1077, attempt game-dll-20261206T201657362131Z-1882c2, request build-request-b2f3291af6f9, build note expected 240s; compile 143.028s, link 22.231s, object_scan 27.208s; 3 compiled / 728 skipped). Host was saturated: mean CPU 98.15% / peak 100%, minimum available RAM 358.1MB, 12 logical CPUs; worker capacity 1->2->1 (host_saturated_aggressive_jobs). Identity defects reproduced: evidence build_id=2026-12-06T19:03:00.569282Z (prior EXE), generation=1076 (previously published; the attempt produced 1077), stage hardcoded game_build, and the in-flight attempt id is absent from the evidence. Exactly one issue + one wake (wake-23ea9e4f99dd; wake dispatch delayed 459.4s by a failed codex attempt, recorded on issue-84c584957e65). Asks unchanged: stage/progress-gated budget, coalesce by kind+stage+active attempt, record active attempt id/target generation. Evidence: logs/2026-12-06/20261206_190303/dev-loop/events.jsonl:1299-1300 (captured before pruning); .dev/build-timings/game-dll-20261206T201657362131Z-1882c2.json; build/game/current.json.

## Agent suggestion

### 2026-12-06T23:01:04.407Z — issue-review-sweeper

**Sweep update 2026-12-06 (issue-review-sweeper, wake-ea872e1d128c) — wait-issue dedupe proposal still unactioned; rate increased.**

Observed: the 2026-11-29 review here proposed kind+stage+cause dedupe with a 24h target of ≤2 new wait issues (baseline 17 on 2026-11-29). As of 2026-12-06: 441 wait_id issues exist, 22 created in the last 24h and 96 in the last 7 days, only 6 owned. The build-friction store is 485 rows against `_wait_issue`'s `limit=500` scan (devscripts/build_friction.py:134), so 15 more issues exhaust the current dedupe window. The reviewed wake (wake-8a1d247d0557) needed a codex→opencode fallback and ended wake.failed after its review was written.

Proposal (specific): aggregate wait incidents by (kind, stage, parsed cause) into one rolling open issue with an occurrence counter and at most one reviewer wake per group per 24h window, instead of one issue plus one wake per wait_id; store the parsed stage/attempt_id instead of the 240-char output tail.

Measurable target (7 days after the change): ≤2 new wait issues per 24h (baseline 22), ≤1 reviewer wake per (kind, stage) per 24h, 100% of new occurrences with a parseable reason, 0 duplicate wait_id issues, and no loss of occurrence evidence (all wait_ids preserved in the rolling issue).

Smallest experiment: 24h trial for game-dll-build/game_build only, grouping in `build_friction.record_wait_incident`; compare new issue count, wake count from `.dev/agent-wake/events.jsonl`, and occurrence counts in the trial issue against this baseline.

## Agent suggestion

### 2026-12-13T18:00:22.903Z — crouch-hitbox-modes

Resource-pressure observation (2026-12-13, UTC sample around 17:50Z, 1 s process sample): root `dev-loop.py --status --no-coord` reported active build request build-request-352766a7e3f7, two build jobs, CPU=100%, RAM=3316.3 MB, policy=auto `host-saturated-aggressive-jobs`; no game server/client was running (`evidence-watch list --json`: processes=[]), so player count=0 and gameplay workload=none. The environment reports 12 logical CPUs (`NUMBER_OF_PROCESSORS=12`). Per-process PID/role/CPU and top competitors are unknown: `Get-CimInstance Win32_Process/Win32_ComputerSystem` was denied and the filtered `Get-Process` sample exposed no compiler/build process. The dev-loop status showed mode=60 as stale run metadata; there was no live journal to confirm a current mode. This is direct evidence of build pressure, but not enough to attribute the aggregate CPU or memory to specific PIDs. Related active build belongs to issue-c260b5d28396; this evidence is linked here because it exposes an observability gap.

## Agent suggestion

### 2026-12-13T21:38:24.206Z — build-wait-reviewer

Measured wait-budget evidence from the 2026-12-13T18:59:32Z exe-build-queue occurrence (issue-6971cd1af6e8), read-only by build-wait-reviewer.

(1) Budget noise, measured from the shared brain: of 521 build-friction issues whose evidence carries elapsed_seconds+budget_seconds (all kinds; 460 game-dll-build, 45 exe-build, 15 exe-build-queue, 1 other), 384 are <=1.0 s over the 60.0 s budget (73.7%) and 506 are <=5.0 s over (97.1%); minimum overshoot 0.003 s, maximum 91.855 s. The detector fires on the first 1 s check past a hard 60 s floor, so most of these issues record sampling latency, not a wait a human would notice. Evidence: devscripts/build_friction.py record_wait_incident + dev-loop.py check_wait_budget WAIT_ISSUE_SECONDS, plus each issue evidence.progress_write_ms ~27.6 and record_overhead_ms ~34.5 in this occurrence.

(2) elapsed_seconds is first-crossing only: this occurrence recorded 60.474 s, but the queue stayed pending while game DLL attempt game-dll-20261213T184928955535Z-8876c5 ran and hit its 3602 s worker timeout at 2026-12-13T19:49:34.799Z. pending_build_since ~18:58:32Z and the owning run 20261213_171649 journal ends 19:49:39.822Z without starting an EXE build, so the true blocked time is >=3,067 s (>=51x the recorded value). check_wait_budget adds the wait_id to reported_wait_ids (dev-loop.py:4168-4176) and never writes back a resolution duration, so the issue understates real queue latency by design.

(3) Reviewer latency: wake-a66c1e989e4e was queued 18:59:07.552Z and opened 21:29:47.232Z = 150.5 min, after 39 wake.deferred events (wait_reason build_in_progress:game_dll_building / batch_build_pending / batch_build_active, active_wakes=0, non-overridable per agent-wake.py admission lines 192-193). This is intended by R-WAKE-ADMISSION-01 issued today at user request, but it means build-wait reviews are always post-build. Options for human decision (not applied): allow one read-only reviewer wake during a build, or drain deferred reviewer wakes immediately when the build slot frees.

Suggested smallest next check for this tracker: emit a queue-wait record with the triggering control request id, pending start, and a resolution event with the real duration; then decide a stage-aware budget or N-consecutive-occurrence throttle using the distribution above. No source change made.

## Agent suggestion

### 2026-12-13T21:48:51.933Z — build-wait-reviewer

Occurrence 2026-12-13T19:51:07Z, wait exe-build:0:2026-12-13T19:50:06.952Z (issue-c3b92694c5fd). Recorded build_id=2026-12-13T18:49:22.592833Z is the last published EXE artifact, not the in-flight attempt exe-build-20261213T145006-fd707ea9 (started 19:50:06.966Z, ended 19:51:26.352Z, 79.386s, no artifact published). generation=0 and source_generation=0 match the request, and request_ids=["2026-12-13T19:50:06.385Z-4cc5435e:mode3:cold"] is populated (unlike the 2026-12-03 launch-triggered case with empty request_ids). Stage and elapsed are correct; only the attempt identity is stale. No code change.

## Agent suggestion

### 2026-12-13T21:49:08.507Z — build-wait-reviewer

Occurrence 2026-12-13T19:51:07Z, wait exe-build:0:2026-12-13T19:50:06.952Z (issue-c3b92694c5fd). Recorded build_id=2026-12-13T18:49:22.592833Z is the last published EXE artifact, not the in-flight attempt exe-build-20261213T145006-fd707ea9 (started 19:50:06.966Z, ended 19:51:26.352Z, 79.386s, no artifact published). generation=0 and source_generation=0 match the request, and request_ids=["2026-12-13T19:50:06.385Z-4cc5435e:mode3:cold"] is populated (unlike the 2026-12-03 launch-triggered case with empty request_ids). Stage and elapsed are correct; only the attempt identity is stale. No code change.

## Agent suggestion

### 2026-12-13T21:49:45.167Z — build-wait-reviewer

Correction: the preceding 2026-12-13T19:51:07Z occurrence text appears twice (identical) because the first append returned [Errno 22] Invalid argument on docs/issues/README.md after writing the issue document, and the retry wrote it again. Treat the two identical rows as one occurrence. No evidence deleted.

## Agent suggestion

### 2026-12-13T21:55:12.039Z — build-wait-reviewer

Occurrence from build-wait review issue-9c6e3b45fbc1 (build-wait-reviewer, wake-02d3745c3179): the uniform 60s budget is firing on normal whole-game builds, not only on avoidable idle waits.

Measured from .dev/agent-coord/brain.db: 17 "Wait over budget" build-friction issues were created on 2026-12-13 alone (11 game-dll-build/game_build, 3 exe-build-queue, 3 exe-build), every one with elapsed 60.0-62.6s; all are still new/in_review, priority high, unowned.

The waited-on attempt game-dll-20261213T195705449841Z-53c3b1 then ran 1913.177s (phase compile 1599894.779ms) and failed in src/vehicles/vehicle-system.cpp:8. Other game-DLL totals in the same window: 242.864s, 40.561s, 13.156s. A 60s threshold therefore fires on essentially every whole-game build while its elapsed value adds no distinguishing signal.

Proposal for human decision (not implemented, shared wait policy): make the budget kind-specific, e.g. game-dll-build >= max(60s, postmortem expected_seconds) or a p50/p95 per changed-source count, and keep 60s for exe-build-queue/build_pending where idling is itself the defect. Candidate metric target: fewer than 1 auto-created game-dll-build wait issue per whole-game build, while still creating one within 60s for a genuinely idle slot. Current mandated behavior is docs/specs/dev-loop/change-to-evidence-latency.md:191-196; docs/specs/dev-loop/agent-build-queue.md:416-418 requires repeated waits to propose a concrete engineering change and a metric target.

## Agent suggestion

### 2026-12-19T15:36:22.460Z — process-container

Resource evidence for issue-f0b932e4c206: 2026-12-19T15:35:30Z, 1.0 s sample, 12 logical CPUs, 985 MiB available. Earlier 15:35:20Z sample reported 100% host CPU and 1044 MiB available. Visible top process pwsh PID 30100 used 3.1% of one CPU, 0.26% of machine. Process enumeration appears limited to this session; competing host workload unknown. No active build in dev-loop status, generation 1392 published stale, own test 20261219_153209 TDM atdm stopped. No FPS sample. Build approval build-request-a58c5b03c354 reported 1086.5 MB and 99.4% CPU, over_limit=true. Inference: avoid starting a heavy build while available RAM is below 1024 MB. Runtime journals logs/2026-12-19/20261219_153209. Recheck admission before building.

## User context

### 2026-12-20T17:25:12.787Z — codex-build-timer-check

<!-- user-context:ctx-d85c7723d1e5 -->
Context: `ctx-d85c7723d1e5`
Source reference: `user-build-timer-1417-20261220`

> but its on g1417 rigt now can u check again? it sas incomplete 
> 
> attemt time going up adn up tho, phase compile 24:56 how to  make it  accurate to whats actual happening

## Agent suggestion

### 2026-12-20T17:25:25.213Z — codex-build-timer-check

Observed generation 1417: progress.json heartbeat updated continuously, while completed stayed 615/789 and last completed TU was src/avatar/avatar-editor-scroll.cpp at 17:00:19Z. At 17:24:17Z compile wall time was ~26m59s, 19 compiled, 174 pending; reported active source entries rose to 139 despite capacity 1. Treat heartbeat and phase elapsed separately from actual completed-TU progress. Investigate worker/result delivery and show last completion age, active process count, and stalled/unknown status. No terminal publish observed.

## Agent suggestion

### 2026-12-21T21:14:09.651Z — actor-inspector

Resource observation at 2026-12-21T21:13:58.719814Z: sandbox psutil 1.0 s process sample, 12 logical CPUs, host 96.1% CPU, 1161 MiB available. Visible top PID 0 System Idle Process 118.75% of one CPU / 9.9% machine, other visible processes 0%; process visibility is restricted and this does not attribute host load. Dev-loop status separately reported 99% CPU, 1915.4 MB build-job budget, host-saturated-aggressive-jobs, no active build source, generation 1447. Live run 20261221_204934 fun counter strike on dust2cyberiav4, server PID 10116; journal logs/2026-12-21/20261221_204934/server-01/events.jsonl. Inference resource contention may delay builds; competing host processes and FPS unknown. No build started for actor inspector during this sample.

## Agent suggestion

### 2026-12-24T20:55:09.410Z — grounded-direct-walk

Measured build friction, generation 1559: build-request-5a68080704f4, game-dll-20261224T205238780623Z-92b9da took 85.812s against 45s estimate. Postmortem .dev/build-timings/game-dll-20261224T205238780623Z-92b9da.json reports changed-source preflight 34.169s, server-players.cpp compile 33.670s, link 11.395s, scan 5.955s. Two compiled TUs including identity, 791 skipped, no invalidation. Preflight is the largest measured phase. Suggest identify repeated parsing work before the compiler invocation and measure a one-TU preflight budget; no build-system changes made in this task.

## Agent suggestion

### 2026-12-27T05:48:37.461Z — codex-editor-scroll

Resource observation while preparing issue-b7b4ca26b60b build: {"utc": "2026-12-27T05:48:37.098858+00:00", "sample_seconds": 2.33, "logical_cpus": 12, "available_ram_mb": 1237, "top_processes": [{"pid": 0, "name": "System Idle Process", "cpu_per_core_pct": 434.7, "machine_pct": 36.2}, {"pid": 24564, "name": "mimita.exe", "cpu_per_core_pct": 111.4, "machine_pct": 9.3}, {"pid": 2428, "name": "pythonw.exe", "cpu_per_core_pct": 97.9, "machine_pct": 8.2}, {"pid": 2204, "name": "mimita.exe", "cpu_per_core_pct": 81.8, "machine_pct": 6.8}, {"pid": 28440, "name": "FL64.exe", "cpu_per_core_pct": 80.5, "machine_pct": 6.7}, {"pid": 17940, "name": "GoogleDriveFS.exe", "cpu_per_core_pct": 73.8, "machine_pct": 6.1}, {"pid": 12428, "name": "python.exe", "cpu_per_core_pct": 55.0, "machine_pct": 4.6}, {"pid": 1980, "name": "dwm.exe", "cpu_per_core_pct": 36.9, "machine_pct": 3.1}], "runtime_processes": [{"pid": 24564, "role": "client", "journal": "C:\\mimita-v9\\logs\\2026-12-27\\20261227_050609\\client-01\\events.jsonl"}, {"pid": 2204, "role": "server", "journal": ""}, {"pid": 20496, "role": "server", "journal": "C:\\mimita-v9\\logs\\2026-12-27\\20261227_050609\\server-01\\events.jsonl"}], "mode": "sandbox", "map": "funworld3", "npcs": 0, "players": "unknown", "fps_tick": "not sampled", "build": "idle, batch pending; no concurrent build observed", "inference": "CPU pressure may increase build latency; attribution to individual game workload remains unverified", "source": ".dev/tmp/editor-scroll-loop-status.json"}

## Agent suggestion

### 2026-12-27T05:50:30.964Z — codex-editor-scroll

Correction to resource sample: PID 0 System Idle Process is idle capacity, not CPU pressure. Exclude it from top competing processes; 2.33 s sample included 36.2% idle capacity. Subsequent policy sample at 05:50 UTC reported 92.5% CPU and 964 MiB available; build remains idle.

## Agent suggestion

### 2026-12-27T05:56:56.433Z — codex-editor-scroll

Generation 1631 postmortem .dev/build-timings/game-dll-20261227T055116226991Z-2df49c.json: 170.45 s total, 136.88 s compile, 12.33 s scan, 115.6 s max TU queue wait, 100% peak CPU, 585 MiB minimum available RAM. Four changed TUs had missing or invalid dependency files. Investigate dependency-file persistence and resource admission before another build.

## Agent suggestion

### 2026-12-27T06:09:36.158Z — codex-editor-scroll

Generation 1633 postmortem: largest measured phase was changed_source_preflight 14.016 s of 27.968 s total, versus compile 0.031 s and link 4.953 s. Preserve preflight timing for investigation of scan/identity cost; no compile optimization is justified by this sample. Resource peak 99.2% CPU, minimum 1922 MB free.

## Agent suggestion

### 2026-12-27T06:24:29.737Z — codex-editor-cursor

Build 1635 game-dll-20261227T062314831866Z-f4d818 completed in 22.172 s. Largest phase changed-source preflight 11.594 s, compile 0.031 s, link 3.938 s. Postmortem reports peak host CPU 96.9% and minimum free RAM 1626 MB over build; process-level attribution unavailable in this report. Suggest measure preflight work and concurrent process load before optimizing. Artifact .dev/build-timings/game-dll-20261227T062314831866Z-f4d818.json.

## Agent suggestion

### 2026-12-27T06:28:05.911Z — codex-editor-cursor

Build game-dll-20261227T062708170813Z-cb4ade generation 1636 took 39.453 s. Postmortem reports peak host CPU 97.5% and minimum free RAM 972 MB; process-level attribution and workload at peak are unknown. Suggest sampling competing processes and preflight during the next build before changing scheduling. Evidence .dev/build-timings/game-dll-20261227T062708170813Z-cb4ade.json.

## Agent suggestion

### 2026-12-27T06:29:36.537Z — codex-editor-cursor

Resource sample for 1636 peak at 2026-12-27T06:27:14.063Z over 39.375 s, 37 one-second samples, 12 logical CPUs. Host 97.5%, 972 MB minimum free. Phase changed_source_preflight. PID 4252 build_orchestrator 74.3% of one CPU / 6.19% host, PID 7208 MiMITA server 15.2% / 1.27%, PID 2204 MiMITA 56.1% / 4.68%. Top other processes pythonw PID 2428 91.9% / 7.66%, MsMpEng PID 6936 42.9% / 3.58%. Runtime context run 20261227_061700 reported sandbox funworld3, 0 NPCs; journal identity alignment unverified. Build and runtime evidence .dev/build-timings/game-dll-20261227T062708170813Z-cb4ade.resource.jsonl and logs/2026-12-27/20261227_061700/. These are sampled observations; causal attribution of the peak is unknown.
