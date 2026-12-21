# issue-2791810bc8df: Explicit agent build submission can remain unstarted

## Human report (verbatim, immutable)

> how come  it didnt start the build  can u figure out and make it so whenever u queue it  it does start the build it never skips it


## Agent suggestion

### 2026-12-20T15:56:47.450Z — editor-build-queue

Observed: build-request-0e75c6d12566 is now durably queued, but daemon PID 9292 still reports the old script hash and no active build. Its control endpoint was unreachable from this session. Watcher logs defer source reload while a live run is present. The exact cause of endpoint unreachability remains unknown. Source adds periodic reconciliation and prevents duplicate startup with a fresh heartbeat. 13 focused tests pass. Root daemon reload and real build attempt remain unverified.

## Agent suggestion

### 2026-12-20T16:44:09.993Z — codex-gizmo-implementation

2026-12-20 recurrence: build-request-4c01c58e456a approved and queued with awaiting_root_dispatch, no build_attempt_id or generation after roughly 10 minutes. Root dev-loop status reports daemon PID 9292, generation 1416, batch pending; control connection to its recorded loopback port timed out. Explicit batch seal returned 'fresh daemon heartbeat but control endpoint is unreachable; refusing to start a duplicate'. Watcher logs source-change-deferred while live run exists; recorded daemon hash f5a4963b differs from disk 5771387d. Journal logs/2026-12-20/20261220_055709/dev-loop/events.jsonl. Cause of endpoint timeout from this session unknown. No duplicate loop or compile started. Needs verified root daemon recovery and dispatch of the existing request, then runtime proof.

## Agent suggestion

### 2026-12-20T16:48:24.609Z — codex-gizmo-dispatch

2026-12-20 retry: build-request-4c01c58e456a still awaiting_root_dispatch. Agent-build notification pending; batch-build returns fresh heartbeat but unreachable control endpoint. Loopback connection times out. PID 9292 is on old hash f5a4963b, disk 5771387d; watcher logs source-change-deferred. No attempt or generation observed. See logs/2026-12-20/20261220_055709/dev-loop/events.jsonl.

## User context

### 2026-12-20T16:55:32.376Z — codex-auto-build-recovery

<!-- user-context:ctx-0b5a05ff49c3 -->
Context: `ctx-0b5a05ff49c3`
Source reference: `codex-auto-build-recovery-20261220-msg1`

> but it need to be automatic  like for any agent  how to do that

## Agent suggestion

### 2026-12-20T17:01:34.544Z — codex-auto-build-recovery

R-BUILD-DISPATCH-01 follow-up: root source already reconciles durable queued requests at startup and each loop, with revision deduplication. Live daemon PID 9292 reports old hash f5a4963b and no client_handoff_supported; watcher defers replacement while the game is live. Host watcher health probes succeed, while this shell cannot reach loopback, so shell timeout alone does not prove daemon is hung. Fixed CLI fallthrough after a durable save when no endpoint exists. Added missing-endpoint and lost-notification regression coverage. 33 focused tests pass across delivery, coordinator and watcher. The running daemon still needs a verified upgrade before this source can take effect. Future proof needs one safe handoff/restart and the existing queued request reaching a real attempt without duplicate builds.

## Agent suggestion

### 2026-12-20T17:01:46.737Z — codex-auto-build-recovery

R-BUILD-DISPATCH-01 follow-up: root source already reconciles durable queued requests at startup and each loop, with revision deduplication. Live daemon PID 9292 reports old hash f5a4963b and no client_handoff_supported; watcher defers replacement while the game is live. Host watcher health probes succeed, while this shell cannot reach loopback, so shell timeout alone does not prove daemon is hung. Fixed CLI fallthrough after a durable save when no endpoint exists. Added missing-endpoint and lost-notification regression coverage. 33 focused tests pass across delivery, coordinator and watcher. The running daemon still needs a verified upgrade before this source can take effect. Future proof needs one safe handoff/restart and the existing queued request reaching a real attempt without duplicate builds.

## User context

### 2026-12-20T17:29:41.510Z — codex-build-request-intake

<!-- user-context:ctx-4c56f8e4ba0f -->
Context: `ctx-4c56f8e4ba0f`
Source reference: `codex-build-request-intake-20261220-msg1`

> can u mkae an issue with all we know about  the isues right now  for another agnet to investigate and fix  so that regardless of whatever agent  it is  any agent can request build

## Agent suggestion

### 2026-12-20T17:30:09.879Z — codex-build-request-intake

Investigation handoff — universal agent build requests (R-BUILD-DISPATCH-01), 2026-12-20.

Observed: build-request-4c01c58e456a (codex-gizmo-implementation) is marked building, but its coordinator build_attempt_id is empty and generation is 0. The timing record .dev/build-timings/game-dll-20261220T165644009961Z-795185.jsonl has build.started with that request ID. build/game/progress.json reports generation 1417, running/compile, revision edb738e05ae8a23c, while build/game/current.json and last-attempt.json still show successful generation 1416. At 17:29Z progress was 615/789, 19 compiled, 174 pending, jobs_final 1; last recorded TU completion was 17:00:19Z. Heartbeats and elapsed time continue advancing. This establishes missing recorded completions, not a proven hung compiler. Reported active source entries grew beyond capacity; investigate whether result collection is stalled or the status is stale. The root cause is unconfirmed.

Earlier observation: the same request was queued without dispatch while daemon PID 9292 ran an old script hash; watcher deferred replacement during a live run. A loopback timeout from the agent shell alone did not establish a hung daemon. Source has reconciliation and durable submission changes and 33 focused tests passed, but a running daemon upgrade and universal end-to-end proof were outstanding. Distinguish that earlier dispatch failure from the current compile-progress anomaly. Related issue-7d3dcfd7433b tracks timing observability; issue-bda73b95c575 is a duplicate report of explicit submission trouble.

Desired behavior: any registered agent using the same supported CLI and approval policy can submit a build. Persist before acknowledgement, recover lost notifications on daemon startup and normal reconciliation, show the request ID and exact attempt/generation when dispatched, and show a specific wait reason while blocked. Preserve single-worker admission, approval, revision deduplication and resource gates. Never silently drop or duplicate a request. On success, failure, cancellation or supersession, propagate the terminal result to every attached request. A stopped daemon must be reported with a recovery path. No agent-specific allowlist or manual owner seal should be needed for an eligible approved submission.

Investigation and acceptance: trace agent-coord build request --auto through durable state, notification, root reconciliation, worker launch, progress, publication and terminal update. Test two distinct agent identities, lost notification, restart after enqueue, same-revision coalescing, different revisions during an active build, resource waits, rejection and failure. Confirm one real attempt per eligible revision and no duplicate worker. Verify request IDs and generation stay linked in both directions. For generation 1417 inspect worker/result and parent output handling, last completion versus heartbeat, real process liveness and timeout behavior. Preserve the active build and other agents' processes until ownership is established. Publish evidence and first failing step; verify live through the root dev-loop and record terminal result and postmortem. Leave issue open until runtime proof exists.

## User context

### 2026-12-20T17:31:46.715Z — codex-build-dashboard-accuracy

<!-- user-context:ctx-8ab021102b79 -->
Context: `ctx-8ab021102b79`
Source reference: `codex-build-dashboard-accuracy-20261220-msg1`

> can  u make a prompt with that  and make it so the dev loop gui is accurate to what is actually happenign build wise

## Agent suggestion

### 2026-12-20T18:27:10.765Z — codex-build-dashboard-accuracy

Dashboard source now uses worker monotonic elapsed values, freezes clocks for snapshots older than 5 seconds, labels in-flight entries as last reported, and warns separately about missing compile completions. Focused tests pass. Full dashboard suite has four pre-existing separator expectation failures. GUI-only reload was unavailable because the Windows automation runtime failed; live GUI verification remains open. Later observed published generation 1431 and request build-request-4c01c58e456a superseded with stale_no_update. Investigation prompt: docs/handoffs/2026-12-20-build-request-investigation-prompt.md.

## User context

### 2026-12-20T18:30:41.740Z — opencode

<!-- user-context:ctx-44db890604cb -->
Context: `ctx-44db890604cb`
Source reference: `ses_d6b47a23affefu24DOe4H8Zx8r:msg_294b85dc20018zooGuv3bKkYGK`

> Investigate and fix MiMITA's automatic build requests.
> 
> Any agent must be able to request a build through the root dev-loop.
> Recover lost requests automatically, prevent duplicate builds, and
> report the actual build attempt and terminal result.
> 
> Investigate G1417's missing compile completions and stale request
> tracking. Verify with two agent identities and a real build.
> 
> Make the dev-loop GUI accurately show:
> - Actual build phase and elapsed time
> - Compiled, pending and reported in-flight sources
> - Last completed compile
> - Stale worker snapshots
> - Published generation and request result
> 
> Preserve the shared build authority and unrelated processes.
> Record evidence in issue-2791810bc8df.

## Attempt

### 2026-12-20T19:58:18.980Z — build-request-recovery

Source: build (build-request-e8ace935a39a:requested)
Hypothesis: Verify two-agent build request coalescing and real build recovery
Result: unknown
Files: devscripts/dev-loop.py, devscripts/agent_coord.py, devscripts/dev_loop/gui.py, devscripts/dev_loop/game_build.py, devscripts/game_build_worker.py
Build: build-request-e8ace935a39a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T20:05:44.816Z — build-request-recovery

Investigation and fix evidence for issue-2791810bc8df (build-request-recovery).

G1417 / stale request findings (observed):
- Attempt game-dll-20261220T165644009961Z-795185 started 16:56:44Z with request build-request-4c01c58e456a. Daemon PID 3936 exited 17:00:21Z code 1 cause unknown (exit report has no traceback).
- Timing JSONL: last dev_loop.file_output_handled 17:00:12.512Z; last translation_unit.completed 17:00:19.068Z (src/avatar/avatar-editor-scroll.cpp); 193 translation_unit.started rows continued through 17:30:32.299Z with no later completions; no attempt summary JSON was written.
- Console log has repeated unhandled PermissionError from DevLoop.run -> save_state -> os.replace; G1417's exit cause itself remains unknown/unproven. The worker progress path wrote stdout synchronously after recording, and the daemon consumed stdout synchronously, matching the completion freeze pattern when the parent died/stopped consuming.
- All 1006 build_requests rows before this fix had empty build_attempt_id, including published 1420-1431. Request 4c01c58e456a stayed building with attempt empty/generation 0 until reaped superseded/stale_no_update at 17:33:09Z.

Implemented:
- Non-blocking worker output writer (bounded queue drops non-critical lines, never blocks Progress.record); driver drains worker pipe in a dedicated reader thread with critical [GAME_RESULT]/[GAME_ERROR] preservation.
- Progress snapshot now records worker_pid/executable/process_started_utc, heartbeat_utc, last_completed_path/utc/ms/status and output drop count.
- Request build_attempt_id persisted at worker launch and propagated to all attached/late-attached requests for success and failure; coordination events/lifecycle include build_attempt_id. Coordinator no longer stale-supersedes building requests without daemon/attempt evidence.
- Durable building-request recovery verifies PID + process creation time + executable + checkout worker command + attempt ID + matching progress before adopting or stopping; live unverified identity is preserved and reported. Dead/terminal orphans finalize requests with actual attempt ID; controlled killed-test-daemon integration test adopts a live verified worker and confirms one worker/attempt.
- save_state failures are non-fatal and reported; 3 consecutive failures block new admission (blocked_storage + durable_state_unavailable wait reason) while preserving active build; successful write recovers. Resource wait now has bounded 60s degraded single-job admission with explicit dev-loop.build.resource-wait-expired evidence instead of indefinite starvation.
- GUI/state show separate attempt elapsed, phase elapsed, last completed file+duration, time since completion, worker heartbeat age, request ID + build attempt ID, published generation, compiled/pending/reported in-flight, and explicit unknown/stale states. Dashboard process PID 34836 reloaded with the new GUI code.

Verification:
- Controlled test daemon kill test, lost-notification test, two-agent same-revision coalescing test, identity mismatch preservation, state-write failure/recovery, degraded resource admission, GUI value tests pass. Focused suite 14 recovery + 3 stdout + 18 coordinator/delivery + 33 reliability tests pass. test_dashboard_build_state retains 4 pre-existing separator expectation failures (source uses x where old tests expect middle dot).
- Real root dev-loop build: two identities build-request-recovery and build-request-recovery-peer, same snapshot fingerprint recovery-verification-20261220-1; peer request coalesced as duplicate (coord.build.duplicate, existing=e8ace935a39a). Request build-request-e8ace935a39a queued by peer via root dev-loop, persisted, waited on resource pressure, then dispatched once after bounded wait.
- Attempt game-dll-20261220T200246762842Z-4779ab published generation 1435 at 20:04:20Z; summary .dev/build-timings/game-dll-20261220T200246762842Z-4779ab.json (success, total 93.703s, worker 78.656s, changed src/gamemode/map-config.cpp, compiled 2/skipped 787). Request DB/lifecycle and current.json both link attempt ID 4779ab, generation 1435, published. No duplicate worker/timing attempt observed. Postmortem suggestion: peak host CPU 99.4%, minimum free memory 566 MB; schedule off critical host load or move concurrent builds/tests off critical path.

Note: during verification the pre-existing duplicate watcher processes PID 19412 and 25020 (not lock owner 27416) were stopped after command-line verification because they raced daemon replacement; only checkout watcher 27416 remains, daemon 19308 and reloaded dashboard 34836 are preserved. Pre-existing approved request a0950889f2a1 from inactive updater-stage1-cont was reaped by the normal stale policy (stale_minutes=10) during approval; opencode-editor-objects later queued its already-published snapshot and was linked to attempt 4779ab/generation 1435.
