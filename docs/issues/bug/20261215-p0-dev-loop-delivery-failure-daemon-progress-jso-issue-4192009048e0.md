# issue-4192009048e0: P0: Dev-loop delivery failure: daemon progress.json crash kills client, no hot-swap rollback or post-build launch proof, unresponsive diagnostics, redundant builds

## Human report (verbatim, immutable)

> PRIORITY P0 — DEV-LOOP DELIVERY FAILURE
> 
> Investigate and repair the root dev-loop infrastructure.
> 
> Observed failures:
> 
> - Generation 1277 published successfully.
> - Client exited during game.generation.old_shutdown.
> - Root dev-loop daemon exited with code 1.
> - Watcher reported 30 consecutive unresponsive checks.
> - No game crash artifact was generated.
> - Subsequent client exited during normal driving.
> - Server remained alive.
> - Concurrent agent changes caused integration build failures.
> 
> REQUIREMENTS:
> 
> 1. Identify the actual cause of each exit.
>    Do not assume they share the same cause.
> 
> 2. A successful build must automatically be followed
>    by normal launch verification.
> 
> 3. A failed DLL hot swap must preserve or restore
>    the last known-good generation.
> 
> 4. Daemon unresponsiveness must generate actionable
>    diagnostic information.
> 
> 5. Every unexpected process exit must record:
>    - Exit code.
>    - Exit reason, if observable.
>    - Process identity.
>    - Active generation.
>    - Last lifecycle event.
>    - Relevant logs.
>    - Crash artifact, where applicable.
> 
> 6. Prevent competing agents from requesting
>    redundant builds of the same source snapshot.
> 
> 7. Verify normal mode 60 launch, gameplay,
>    DLL hot reload and continued gameplay.
> 
> 8. Add regression tests so these failures cannot
>    silently recur.
> 
> Do not modify RocketGPU physics or gameplay behavior.
> 
> Deliver evidence, not just a successful compilation.


## Assignment

### 2026-12-15T07:07:05.611Z — Atlas

Owner: Atlas v2

## Attempt

### 2026-12-15T07:35:00.541Z — Atlas

Source: build (build-request-f24aaa210432:requested)
Hypothesis: P0 dev-loop delivery reliability repair and automatic post-build verification
Result: unknown
Files: devscripts/dev-loop.py, devscripts/dev-loop-watch.py, devscripts/dev_loop/state.py, devscripts/dev_loop/hotswap.py, devscripts/dev_loop/post_build_verify.py, devscripts/dev_loop/source_snapshot.py, devscripts/agent_coord.py, devscripts/check-dashboard-launch.py, src/host/host-runtime.cpp, src/host/host-runtime.h
Build: build-request-f24aaa210432 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-15T07:35:18.268Z — opencode

<!-- user-context:ctx-30d385a91de0 -->
Context: `ctx-30d385a91de0`
Source reference: `ses_d875f71b1ffeFxzlYvNJZm15cB:msg_278a08ed80026C1W0BTPf5XzxR`

> You are a subagent spawned by another session.
> Read-only observer task in C:\mimita-v9. Do not modify any files and do not start builds or restart processes.
> 
> A whole-game DLL build was queued for request build-request-f24aaa210432 (integration build for issue-4192009048e0). Wait until that build reaches a terminal result AND, if it publishes successfully, wait until the automatic post-build delivery verification reaches a terminal pass/fail (events dev-loop.post-build-verification.passed/failed or a report under .dev/post-build-verification/). Poll no more than once every ~10 seconds using short python/status/journal reads.
> 
> Report back concisely:
> - build attempt ID, request ID, success/failure, generation, DLL path
> - if failed: first compile/link error text, failed phase, postmortem path and measured slowest stage/cause
> - if published: postmortem path and summary; whether .dev/post-build-verification report exists and its passed/failures/same_pid/client_pid/server_generation/gameplay_events/activation_event; confirmation of whether client/server PIDs stayed alive and whether server/client generation match published generation
> - current generation in build/game/current.json and contents of build/game/last-known-good.json if present
> - dev-loop journal path and any dev-loop.game-generation.ready event fields worth noting.
> 
> Use read-only shell commands. Do not call agent-coord edit or build commands.

## Attempt

### 2026-12-15T07:42:04.684Z — Atlas

Source: build (build-request-edd4c3512a2d:requested)
Hypothesis: EXE resident build for R-DEVLOOP-HOTSWAP-ROLLBACK-01 host-runtime.cpp/h changes that whole-game DLL build did not compile into resident EXE (snapshot already published as game generation 1284)
Result: unknown
Files: src/host/host-runtime.cpp, src/host/host-runtime.h
Build: build-request-edd4c3512a2d generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-15T07:48:09.959Z — Atlas

Build evidence 2026-12-15: build-request-f24aaa210432 published whole-game generation 1284 (attempt game-dll-20261215T073921341220Z-a5333d, no_op=false, duration 66.687s; postmortem .dev/build-timings/game-dll-20261215T073921341220Z-a5333d.json, slowest main-init 16.619s/main-systems 11.94s under resource pressure queue 16.625s). Automatic post-build verification passed: report .dev/post-build-verification/game-dll-20261215T073921341220Z-a5333d.json, same_pid=true client_pid=10476, activation game.generation.activated generation 1284 old_generation 1 at 07:40:29.364Z, server_generation=1284, gameplay_events=10, failures=[]. LKG build/game/last-known-good.json recorded generation 1284 source post-build-hot-reload. First EXE attempt exe-build-20261215T024211-ece4c5dd failed compile phase at src/host/host-runtime.cpp:3088 wide-string path assigned to std::string; fixed with narrowUtf8 helper; no artifact published, game pair preserved.

## Agent suggestion

### 2026-12-15T08:03:56.715Z — Atlas

Final evidence 2026-12-15: (1) Resident EXE attempt exe-build-20261215T025511-ef402e00 published artifact 2026-12-15T07:55:37.809763Z sha256 1225901e7b51092e9b2fc42e9db1c6dc088079ecc911e887cdd916867f067d33; earlier EXE attempts failed on host-runtime.cpp:3088 wide-string assignment (fixed with narrowUtf8) and hostGenerationFromPath forward declaration ordering (fixed); game pair preserved each time. (2) Normal mode-60 launch via build-or-launch with MIMITA_RL_PHYSICS_BACKEND unset at 2026-12-15T08:01:37.611Z passed check-dashboard-launch:daemon 1992, client 35004, server 11340, generations client/server/published=1284, client/server backend rocketgpu default, visible window, snapshots 4, ball serverDriven=true, soft_correct=0, gameplay_probe_ok=true, failures=[], manifest logs/2026-12-15/20261215_080137/run.json. (3) Automatic post-build hot-reload verification generation 1284 passed same_pid client 10476, server_generation 1284, gameplay_events 10 report .dev/post-build-verification/game-dll-20261215T073921341220Z-a5333d.json; normal-launch fallback verifier also passed report .dev/post-build-verification/manual-normal-launch-fallback-1284.json. (4) Runtime rollback probe while client 27252/server 11340 gen 1284 ran emitted game.generation.rollback failed 999/lkg 1284 on both journals and .dev/hotswap-failed.json while LKG stayed 1284 and both processes stayed alive. (5) Exclusive progress.json lock on daemon 21004 produced dev-loop.status.progress-read-failed (PermissionError, attempts=4, action=defaulted, using_cached=true) and health ok=true. (6) Watcher build-time diagnostic artifact .dev/last-dev-loop-unresponsive.json captured phase=receive, elapsed 2002.4ms, error timeout, heartbeat age 2326.9ms, state/log tails; root cause was single-threaded control loop blocked behind slow status, fixed with per-connection threads and regression test proving health bypasses slow status; final daemon 1992/watcher 1232 hash match, health 24.2ms, failures 0. (7) Exit reports in .dev/exit-reports show terminated_by_daemon intents and observed causes, e.g. client 23884 and daemon 21004 stopped_by_request:cli. (8) Focused suites 82 tests passed; build postmortem suggestion for gen1284 is no dominant phase, monitor slowest TUs main-init 16.6s/main-systems 11.9s and queue wait 16.6s under resource pressure (250s queue wait); changelog docs/changelog/2026-12-15/20261215_0802-p0-dev-loop-delivery-reliability.md validated.

## Attempt

### 2026-12-15T15:39:27.429Z — RL-CAMERA-GAMEPLAY

Source: build (build-request-edd4c3512a2d:superseded)
Hypothesis: build build-request-edd4c3512a2d reached superseded
Result: blocked
Build: build-request-edd4c3512a2d generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-17T22:07:53.146Z — human-usability-wave

2026-12-17 human run evidence: hot reload stalls 5.7s/3.6s in synchronous std::filesystem::copy_file rollback copy (host-runtime.cpp). Wave replaces copy with O(1) hard link + immutable fallback; client journals single-writer lock redirects concurrent client to events-pid<PID>.jsonl. Runtime swap timing proof pending (issue-82a323a8ad1d).

## Agent suggestion

### 2026-12-23T18:42:49.234Z — opencode

Build postmortem note for build-request-1e5cd2729df5 (issue-c35ef4b86e74, gen1536): attempt game-dll-20261223T182953309583Z-9033e1 published in 89.0s request->published (80.1s postmortem), no compile/link errors. Slowest TUs: map-editor.cpp 39.2s (queue wait 14.0s), host-log-bridge-module.cpp 14.0s, ui-system.cpp 4.3s (queue wait 52.1s). Peak host CPU 91.9%, min available RAM 695MB under concurrent build/resource pressure. Post-build verification reported failed: normal launch verifier exited code 1 with dashboard launch RPC JSONDecodeError (Unterminated string at col 65518; daemon_pid=21980), report .dev/post-build-verification/game-dll-20261223T182953309583Z-9033e1.json. DLL publish itself succeeded and isolated runtime run 20261223_183254 verified the feature.
