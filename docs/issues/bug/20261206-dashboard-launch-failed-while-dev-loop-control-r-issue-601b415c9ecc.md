# issue-601b415c9ecc: Dashboard launch failed while dev-loop control RPC was unresponsive

## Human report (verbatim, immutable)

> can u  launch mimita thru the dashboard on screen and trace why itsn ot working and when u figure it out  add to accumulatd knowledge somehow  exaactl what why brkoe  how u fixed it  and then a test that we run each time afterawrd to prove that it isnt broken whewn we do gui tests


## Agent suggestion

### 2026-12-06T18:22:30.782Z — dashboard-launch-investigation

Evidence from 2026-12-06: daemon PID 28496 failed authenticated status RPC 45 times while watcher recovery was blocked by an active run/build; after its normal exit the watcher replaced a loaded-source-hash mismatch and dashboard launch completed in 16.06 s. Proposal for follow-up review: expose daemon health and the watcher preservation reason directly in the dashboard launch result, and distinguish RPC failure from executable/client startup failure. Metric: after a GUI launch request, show accepted/rejected plus failure stage/code within 2 s; when unhealthy, preserve the live game pair and make the recovery blocker visible. The trigger for the original RPC failure remains unknown.

## Review (pass)

### 2026-12-06T18:26:07.451Z — dashboard-launch-investigation

Reviewer: dashboard-launch-investigation

Operational recovery check passed once at 2026-12-06T18:13Z: the fresh dashboard request was accepted in 68.9 ms and reached complete/succeeded in 16,057.8 ms; run 20261206_181335_01 recorded matching server/client build identities, client snapshot application, and the game scene was directly observed on screen. This does not close the issue: the original daemon RPC failure cause remains unknown, and later evidence-watch/PowerShell process discovery could not independently corroborate the PIDs in this environment. Follow the repeat check in docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md after each GUI test.

## Attempt

### 2026-12-06T18:28:55.334Z — dashboard-launch-investigation

Hypothesis: Check whether the successful dashboard run remains live after the visual pass; distinguish an exited client/server from stale dashboard state or failed process discovery.
Result: unknown
Build:  generation=0
Run: 20261206_181335_01
First error: Later CUA window inventory had no MiMITA window; evidence-watch returned no process, while .dev/state.json retained the old PIDs as alive. CIM/tasklist access was denied, so cause is unknown.
Evidence: logs/2026-12-06/20261206_181335_01/run.json; .dev/state.json; CUA window inventory; evidence-watch output
Next: Rerun the post-GUI dashboard launch check when no unrelated run/build is active; investigate any fresh failure at the owning daemon/process observer.
Lesson: A successful launch timeline and an old online manifest do not prove sustained liveness; require a current visible window and fresh live process rows.

## Assignment

### 2026-12-06T18:45:11.027Z — rl-physics-handoff

Owner: rl-physics-handoff

## Agent suggestion

### 2026-12-06T18:49:26.982Z — rl-physics-handoff

Follow-up trace and repeatable check (rl-physics-handoff, 2026-12-06T18:50Z).

OBSERVED
1. `authenticated status request failed` is the watcher's 1 s authenticated socket probe (dev-loop-watch.py probe_daemon_status timeout=1.0), not proof the daemon is dead. For daemon 22996 the watcher logged 152 consecutive unresponsive rows while the same daemon still wrote compile results with queue waits up to 782 s. It logged `blocked ... active game run or build; preserved` beside each row by policy.
2. Daemon exits during/after long saturated builds: 28496 exit 0 at 18:12:19Z (caller unknown); 22996 exit 1 at 18:31:04Z right after a coherence-validation failure (sources changed during build); 11352 exit 1 at 18:43:00Z right after a compile failure (src/audio/music-manager.cpp). The game client also exited code 1 at 18:43:00.931Z with no fatal journal event and no crash artifact. All daemon exit reports say cause unknown.
3. Recovery: the watcher restarted the daemon. A fresh dashboard `build-or-launch` at 18:46:57Z succeeded: launch 2026-12-06T18:46:57.275Z, server 30740 reused, client 27436 started, visible mimita.exe window, snapshot events present in logs/2026-12-06/20261206_184657/client-01/events.jsonl.
4. Process scans also failed with [WinError 31] in the same window.

INFERRED, NOT PROVEN
Host saturation (CPU ~100%, low RAM) during whole-game builds makes the 1 s status probe time out. The low-level starvation/lock trigger is still unknown; the daemon exit causes are unknown.

REPEATABLE CHECK (implemented)
- devscripts/check-dashboard-launch.py sends the dashboard's own build-or-launch action and fails closed unless: terminal complete/succeeded report; required stages (server start/readiness or server_reuse); online server+client sharing one build ID; fresh network.client.snapshot.applied for that launch; visible top-level MiMITA window owned by the client.
- Modes: default launch+verify, --check-only (newest report), --force (allow replacing live clients), --json, --timeout.
- Unit tests: devscripts/quality/test_check_dashboard_launch.py (11 cases, passing).
- Verified live: --check-only passed on the 18:46:57 launch; it failed closed correctly on the previous half-dead run (client gone) before the launch.

KNOWLEDGE
Durable record: docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md. A disjoint patch with this evidence was proposed to the current lease owner (proposal-30d3e65c2330); the spec patch is proposal-86ae1551aed9.

## Agent suggestion

### 2026-12-06T18:53:10.348Z — rl-physics-handoff

Follow-up liveness after the 18:46:57 verified launch (rl-physics-handoff).

- The launch passed the complete evidence chain at 18:46-18:48Z (server 30740 reused, client 27436 visible, snapshot events).
- Client 27436 then exited code 1 at 2026-12-06T18:50:07.919Z, observed_by=watchdog, last event runtime.thread.stopped at 18:50:03.082Z, no crash artifacts, cause unknown. A later --check-only correctly FAILS closed (client window absent), so the pass is point-in-time, not sustained.
- Daemon 9664 stayed alive but kept failing the 1 s authenticated status probe (52+ rows) during the same saturated-build window; direct probes with timeout=1 timed out 6/6, while the same daemon answered in ~40 ms earlier when idle. This is direct evidence that the 1 s probe is below the busy-daemon status latency, not that authentication is broken.
- Daemon code path: main() returns 0 after DevLoop.run(); a code-1 exit therefore means an unhandled exception in the daemon. The retained daemon console log (last written 2026-12-04) contains an earlier unhandled PermissionError on build/game/progress.json in print_status, so this crash class is real. Today's tracebacks are not in that log.
- Smallest next diagnostic: install a daemon excepthook/faulthandler that appends exception type, message, traceback, run_id, and PID to the run-scoped dev-loop journal (or a dedicated daemon-crash file), then reproduce. That converts every future code-1 exit from "cause unknown" into a named cause.

## Agent suggestion

### 2026-12-06T19:00:53.583Z — plan-payload-npc-vertical

Recurrence traced 2026-12-06T18:39-18:55Z. Direct observations: launch 2026-12-06T18:39:01.411Z reached complete/succeeded (run 20261206_183901, build 18:38:57:825327c9, server PID 30740, client PID 29224, visible mimita.exe window, network.client.snapshot.applied). Concurrently game-DLL build build-request-46de88d41507 saturated host CPU at 98-100% (minimum available memory 596 MB). Watcher PID 22564 logged 23 consecutive authenticated status-RPC failures for daemon PID 11352 from 18:40:35 to 18:42:55, each followed by 'blocked ... active game run or build; preserved'. The build failed 18:42:56 compiling src/audio/music-manager.cpp:603 (std::string has no member named string). Client last journal event 18:42:56.452Z; exit code 1 observed 18:43:00.931Z with no crash artifacts. Daemon PID 11352 exited code 1 at 18:43:00.938Z and was restarted as 9664; 9664 reached 64 RPC failures and exited code 1 at 18:55:00Z, restarted as 28136. Three daemon code-1 exits in 24 minutes. Cause gap: the watcher started these daemons with stdout/stderr DEVNULL, so no traceback was kept. Change in progress: dev-loop-watch.py now appends daemon output to .dev/dev-loop-console.log. Added executable post-GUI check devscripts/verify-launch.py (fail-closed daemon RPC, fresh terminal stages, live manifest with matching build, live PIDs, visible window, post-launch snapshot, fresh server journal). Unknowns: the daemon exception cause, whether the client exit follows from the daemon exit, and why the status RPC starves under build load. Also observed stale .dev/state.json run_alive/online rows after the game processes stopped, which kept the watcher preserving the unresponsive daemon.

## Agent discussion and suggestions

### 2026-12-06T19:02:04.579Z — plan-payload-npc-vertical

Message: `msg-eaa0c2660bc0` (message)

Subject: issue-601b415c9ecc evidence and shared files

You own issue-601b415c9ecc. I traced a recurrence on 2026-12-06T18:39-18:55Z and appended the evidence to the issue. Summary: launch run 20261206_183901 succeeded with a visible window, then during a saturated game-DLL build the daemon had 23 consecutive authenticated status-RPC failures and exited code 1 at 18:43:00.938Z; the client exited code 1 in the same second. Daemon 9664 repeated this (64 failures, exit code 1 at 18:55:00Z). Three daemon code-1 exits in 24 minutes. I hold edit leases on devscripts/dev-loop-watch.py (now appends daemon stdout/stderr to .dev/dev-loop-console.log instead of DEVNULL), devscripts/verify-launch.py (new executable post-GUI check), and the regression doc. Please do not revert those edits; adopt them if you continue. Unknowns remain the daemon exception cause and whether the client exit follows the daemon exit. Ask if you want me to hand off the leases.

## Agent suggestion

### 2026-12-06T19:21:41.185Z — plan-payload-npc-vertical

Correction to my earlier entry: I did not keep a new verifier. devscripts/verify-launch.py was removed after I found the existing owner devscripts/check-dashboard-launch.py (created earlier today, used at 18:46). I extended that owner instead: authenticated daemon status probe, server/client PID liveness, and journal/manifest freshness with --rpc-timeout and --max-event-age-ms; 15 focused tests pass in devscripts/quality/test_check_dashboard_launch.py. New evidence since the earlier entry: launch 2026-12-06T19:03:03.564Z (run 20261206_190303, client PID 29888) was healthy with a visible window and applied snapshots, then the client exited 19:13:37.721Z with exit code 3221226356 = 0xC0000374 heap corruption (.dev/last-game-client-exit.json). That is a different signature from the code-1 exits. Daemon PID 28136 then had 46 consecutive authenticated RPC failures by 19:15 and check-dashboard-launch.py --check-only reported client dead, window absent, manifest 270.6s stale, daemon control port refusing connections. Inference only: heap corruption matches earlier cache-incoherence signatures recorded for NPC/startup crashes; next discriminating check is a clean-cache rebuild for the current flags identity, then the same launch and check. The daemon exception cause is still unknown; dev-loop-watch.py now preserves daemon stderr in .dev/dev-loop-console.log for the next exit.

## Agent suggestion

### 2026-12-13T19:58:01.788Z — dev-loop-launch-regression

Current read-only regression observation 2026-12-13: python devscripts/check-dashboard-launch.py --check-only failed against only the old report 2026-12-13T16:02:21.641Z (request dashboard-0805e5c9), so it provides no current launch proof. Persisted daemon PID 26736 is not alive and authenticated status RPC fails; server is stopped, client PID 25856 is dead/offline, visible window absent, journals/manfiest are 2.7 to 3.2 hours stale. This localizes the current dashboard path failure before fresh launch admission to an unavailable dev-loop daemon; do not mislabel it an executable launch failure. Separate current build blocker is tracked on issue-eb93e2a0f547: packet registry ledger stale after src/luau/luau-script-host.cpp edits. Next safe step is recover/reuse one authenticated root dev-loop daemon, then rerun the documented GUI launch check once; preserve this stale-report failure as baseline until a new request/report exists.

## User context

### 2026-12-17T19:08:10.549Z — dashboard-launch-investigation

<!-- user-context:ctx-20ddc31326d7 -->
Context: `ctx-20ddc31326d7`
Source reference: `dashboard-launch-investigation-user-20261217`

> how come dev loop launch latest stable mimita exe button not wokring again  do we have like regresison tests or writing what broke and what fixed it for it  canu u tes it and look at the eevnts of it

## Agent suggestion

### 2026-12-17T19:08:50.523Z — dashboard-launch-investigation

Recurrence 2026-12-17: dashboard session 20261216T203804.416057Z-pid7784-deb6666b recorded two build-or-launch failures at 19:02 and 19:04 UTC, no request IDs, reason live after ~2.05 s. Console separately shows daemon PID 22760 crashed at 13:40:54Z on save_state with No space left on device; watcher logged failed writes/restarts. Later recovery referenced a missing dev-loop journal directory. --ensure-running reported startup but check-dashboard-launch.py failed with WinError 10061 for PID 24408. No successful new launch proven. Exact source of live response remains unknown. See regression record for evidence. Recommend verify daemon recovery and fresh GUI launch; investigate bounded log growth and stale journal paths.

## User context

### 2026-12-17T19:12:16.664Z — dashboard-launch-recovery

<!-- user-context:ctx-adc91fb5c7ea -->
Context: `ctx-adc91fb5c7ea`
Source reference: `dashboard-launch-recovery-user-20261217`

> whats wrong  how do we fix it

## Agent suggestion

### 2026-12-17T19:21:28.574Z — dashboard-permanent-fix

Source repair completed in post_build_verify.py, hotswap.py and check-dashboard-launch.py. Verification is PID-scoped with explicit stop intent required for exclusions; unexpected exits still fail. Matching failed marker retired only after verified promotion. 63 focused tests passed. Live launch check passed for generation 1357, run 20261217_191951_01, report .dev/launch-reports/2026-12-17T19-19-51.965Z. Historical 1355 was not re-promoted. Live multi-client stop during a swap remains unproven.

## Agent suggestion

### 2026-12-29T17:31:55.955Z — daemon-gui-reliability

Control framing follow-up, context ctx-6cec230a0707. Live status measured 74949 bytes, exceeding the old single recv(65536). Shared newline framing now passes fragmented UTF-8 tests and live snapshot on client 2320, server 19924, run 20261229_172228. Earlier failure phase was not captured, so the precise cause of that incident remains unconfirmed. Daemon 24144 answered health and status. See docs/changelog/2026-12-29/20261229-dev-loop-control-framing.md.

## User context

### 2026-12-29T17:32:11.301Z — daemon-gui-reliability

<!-- user-context:ctx-6cec230a0707 -->
Context: `ctx-6cec230a0707`
Source reference: `codex-daemon-20261229-01`

```text
why dev loop daemon unreachable lets mkae it so its never not reachable i thougth in events.jsonl it epxoses buttons i press like luau.button.(name of the button in the project).press or unpress or hover etc events we have those?
```
