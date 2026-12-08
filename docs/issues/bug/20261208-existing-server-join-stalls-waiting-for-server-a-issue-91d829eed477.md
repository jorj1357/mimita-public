# issue-91d829eed477: Existing server join stalls waiting for server acceptance; add end-to-end join and packet regression coverage

## Human report (verbatim, immutable)

> how come cant connect to  exisitng server? need regression tests and fix  for this so taht  whenevr u amke a server in the client we have regrssion test to see exact where and why netowkring errors happening bc i cant join a servr i get caught on like waiting for sever accpetance and i cant j oin need regrsion tests for netowrking like all things relating to it test every packet and ensure it works every single thing  and then make that run like every time we do netowrking things


## Agent suggestion

### 2026-12-08T17:20:29.803Z — existing-server-join

Evidence-based intake finding (2026-12-08): evidence-watch.py list --json returned zero MiMITA processes, so there is no live attempt or paired journal to name the failing packet stage. Source locates the UI phrase at mpConnectionHealthText for ConnectionState::WaitJoinAccept; mpTick sends JoinRequestPacket after a join token exists, client processPacket accepts WELCOME/JOIN_ACCEPT, and MimitaNet::processServerPacket validates join token/password/capacity and sends JOIN_ACCEPT or JOIN_REJECT. No root cause is proven. The current devscripts/network_trace.py validates reconnect timing/swap consistency, not the initial join event order or first missing event. Recommendation: reproduce through a pinned dev-loop client/server pair first; extend the existing trace/packet ledger and networking-validation profile rather than create a parallel logger or duplicate dispatch. Acceptance should require end-to-end real join plus explicit packet coverage statuses and automatic networking-change gate. Current packet-ledger codegen proves registry/dispatch classification only, not serialization/transport/validation/apply.

## Agent suggestion

### 2026-12-08T17:20:52.454Z — existing-server-join

Implementation sequencing proposal: phase the scope without weakening the target. First establish a real existing-server join run and trace the first missing event. Then extend a single generated packet-coverage contract for every packet ID (including explicit ignored/reserved statuses), add focused serialization and dispatch probes, complete the real join runtime assertion, and wire the same focused networking suite to the root dev-loop auto-validation trigger for changes under src/network/, packet schemas/ledger, or networking config. Every suite result must say NOT_COVERED when no live transport path was exercised; only pinned client/server journals prove join behavior. Link the networking spec Decision log and this issue from the implementation.

## Agent suggestion

### 2026-12-08T17:24:31.749Z — existing-server-join

Pinned positive-control evidence (2026-12-08; directly observed, not the reported remote attempt): dev-loop listed run `20261208_171924`, client PID 17188, server PID 7648 in shared run identity, artifact/build `2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`, source generation 5, executable `C:\mimita-v9\.dev\builds\2026-12-06T19-03-00.569282Z\mimita.exe`, client journal `logs/2026-12-08/20261208_171924/client-01/events.jsonl`; run manifest `logs/2026-12-08/20261208_171924/run.json`. Direct local endpoint was `127.0.0.1:1357`, map `dust2cyberiav4`. Timeline: connect.requested/preflight at 17:19:35.850Z; UDP transport ready and hello sent at 17:19:36.182Z; server PID 7648 accepted hello and sent 352-byte WELCOME (`send_succeeded=true`) at 17:19:40.508-510Z; client PID 17188 received valid first datagram and emitted `network.client.join.accepted` at 17:19:40.523Z; client map-ready sent at 17:19:40.540Z; server map-ready received and authoritative spawn assigned at 17:19:42Z; client spawn applied at 17:19:42Z. Thus this local positive control does not reproduce the reported existing-server failure. The server-specific journal listed by run.json is absent; both server/client events appear in the client journal, so paired-journal separation is also not proved. `python devscripts/network_trace.py --run 20261208_171924 --json` returned errors=[] with 2340 network events but does not validate join ordering, confirming this tool currently gives no join-specific regression assertion. Additional diagnostic mismatch: transport.open/ready and first datagram say UDP, but client.join.accepted labels transport=ice. Treat this as an event-field accuracy finding, not a join root cause. Artifact is stale relative to current checkout, so it is baseline-only evidence.

## Assignment

### 2026-12-08T17:30:29.376Z — existing-server-join

Owner: existing-server-join

## Agent suggestion

### 2026-12-08T17:32:56.220Z — existing-server-join

Read-only current-window inspection: active `mimita.exe` window (window 855486) visually shows `Connected`, room code `WV6EQUH`, and in-game HUD; this matches run `20261208_171924` / client PID 17188. This is a successful current local session, not the user-reported failed existing-server attempt. We did not click, type, restart, or otherwise control the live process. The current live attempt therefore does not reproduce the report. Need the failed endpoint/room code and whether it is this client/session to discriminate direct UDP vs room/ICE path.

## Agent suggestion

### 2026-12-08T17:44:09.920Z — existing-server-join

Observed in run 20261208_171924, client PID 17188 journal logs/2026-12-08/20261208_171924/client-01/events.jsonl: GUI launched local server PID 28420 at 2026-12-08T17:31:36.879Z, then requested UDP connect at 17:31:36.908Z (29 ms later). Server emitted network.server.transport.ready at 17:31:43.549Z (6,670 ms after launch), followed by network.server.local-gameplay-ready at 17:31:43.559Z. Therefore the current local-host path starts timeouts.connect_timeout_ms while there is no receiving server socket. The observed attempt later connected via registered room code at 17:31:48.759Z, so this evidence establishes the startup race, not the exact reported remote failure. The menu already sets server.code=Creating room... but exits the menu immediately and queues the client join, so the phase is not preserved visibly. Proposed fix: retain the Creating room phase and defer the local client connect request until the child emits network.server.local-gameplay-ready; terminal startup progress remains progress, and only child process exit/startup terminal failure or a post-readiness connect timeout is a failure. Add trace regressions for delayed readiness and premature connection timeout, then runtime-prove with pinned host/client journals.

## Agent suggestion

### 2026-12-08T17:44:22.409Z — existing-server-join

Observed run 20261208_171924, client PID 17188, journal logs/2026-12-08/20261208_171924/client-01/events.jsonl: GUI launched server PID 28420 at 17:31:36.879Z, then requested local UDP connect at 17:31:36.908Z (29 ms later). Server UDP transport became ready at 17:31:43.549Z, 6,670 ms after launch; local gameplay-ready followed at 17:31:43.559Z. This establishes a startup race: the client starts timeouts.connect_timeout_ms before the server can receive packets. This attempt later succeeded via room code at 17:31:48.759Z, so it does not prove the exact remote failure. The menu already says Creating room... but immediately exits that phase and queues a connect. Fix proposal: retain that phase, defer connect until local-gameplay-ready, and treat ongoing server startup/terminal progress as progress; only actual process exit/startup failure or a post-readiness connect timeout is failure. Add delayed-readiness and premature-timeout trace regressions.

## Attempt

### 2026-12-08T17:44:50.586Z — existing-server-join

Source: build (build-request-1a09a13b2dbc:requested)
Hypothesis: Fix the server-startup race that begins client connect timeout before local server transport readiness
Result: unknown
Files: src/gui/gui-main.cpp
Build: build-request-1a09a13b2dbc generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-08T17:52:12.144Z — existing-server-join

Source: build (build-request-1a09a13b2dbc:superseded)
Hypothesis: build build-request-1a09a13b2dbc reached superseded
Result: blocked
Build: build-request-1a09a13b2dbc generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-08T17:52:13.125Z — existing-server-join

Source: build (build-request-59371fe96a6c:requested)
Hypothesis: Fix startup-timeout race and stale session damage presentation backlog before reconnect
Result: unknown
Files: src/gui/gui-main.cpp, src/network/multiplayer-packets.cpp, src/network/pending-victim-damage.cpp, src/network/pending-victim-damage.h
Build: build-request-59371fe96a6c generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-08T17:55:17.602Z — existing-server-join

Source: build (build-request-59371fe96a6c:superseded)
Hypothesis: build build-request-59371fe96a6c reached superseded
Result: blocked
Build: build-request-59371fe96a6c generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-08T17:55:18.781Z — existing-server-join

Source: build (build-request-cf442d26c9a2:requested)
Hypothesis: Fix local-server startup race, expose exact connection timeout stage, and discard stale confirmed-damage queues on teardown
Result: unknown
Files: src/gui/gui-main.cpp, src/network/multiplayer-packets.cpp, src/network/multiplayer-tick.cpp, src/network/pending-victim-damage.cpp, src/network/pending-victim-damage.h
Build: build-request-cf442d26c9a2 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-08T17:55:21.352Z — existing-server-join

Message: `msg-f4c3526262d5` (build-approval)

Subject: Build approval requested: build-request-cf442d26c9a2

Build request build-request-cf442d26c9a2 from existing-server-join is waiting for a peer decision.

Paths: src/gui/gui-main.cpp, src/network/multiplayer-packets.cpp, src/network/multiplayer-tick.cpp, src/network/pending-victim-damage.cpp, src/network/pending-victim-damage.h
Expected seconds: 1800
Why: Fix local-server startup race, expose exact connection timeout stage, and discard stale confirmed-damage queues on teardown

Reply with `agent-coord.py build approve build-request-cf442d26c9a2` or `agent-coord.py build reject build-request-cf442d26c9a2 --reason "..."`.
