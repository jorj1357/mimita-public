# issue-84b3d602c5ba: Server creation crashes before join on RL arena

## Human report (verbatim, immutable)

> need a regerssion test for  creating a server and joining it and connecting and it works bc it crashes and says server failed to start


## Agent suggestion

### 2026-12-20T19:55:50.773Z — server-join-regression

Live regression reproduced on pinned EXE 8a029361 / DLL 1434, run 20261220_195518. Server exits 0xC0000374 before logger.started and client launch; last stdout map-config block id=b1. Evidence logs/2026-12-20/20261220_195518/dev-loop/events.jsonl. Root cause remains unproven.

## User context

### 2026-12-20T19:59:56.821Z — server-join-crash-fix

<!-- user-context:ctx-86df3f01f744 -->
Context: `ctx-86df3f01f744`
Source reference: `codex-server-join-fix-20261220`

> can u  keep going until u launch the game thru dev loop adn it passes rgrssin tests so it doesnt do this again

## Agent discussion and suggestions

### 2026-12-20T20:06:40.364Z — server-join-crash-fix

Message: `msg-f875bfd13c05` (message)

Subject: Server startup crash from mixed header layouts

Generation 1434 stack resolves AuthoredBlock destructor from older snapshot and MapObjectiveConfig move from newer snapshot. I added per-object header signatures to game_build_worker.py. Can the queued build include this worker fix? Is the root dev-loop control endpoint reachable in your session?

## Attempt

### 2026-12-20T20:07:43.069Z — server-join-crash-fix

Source: build (build-request-b891d2d87264:requested)
Hypothesis: Rebuild with new cache header identity validation; prior source revision published with mixed object layouts
Result: unknown
Files: devscripts/game_build_worker.py
Build: build-request-b891d2d87264 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T20:08:37.127Z — server-join-crash-fix

Source: build (build-request-2d9e85a29b5e:requested)
Hypothesis: Fresh build required: prior coalesced generation 1435 started before header signature worker change
Result: unknown
Files: devscripts/game_build_worker.py
Build: build-request-2d9e85a29b5e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T20:09:55.786Z — server-join-crash-fix

Source: build (build-request-a69005b4769b:requested)
Hypothesis: Recompile map config and validate all cached header layouts after server startup heap corruption
Result: unknown
Files: src/gamemode/map-config.cpp, devscripts/game_build_worker.py
Build: build-request-a69005b4769b generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T20:44:07.884Z — server-join-crash-fix

Runtime run 20261220_204141 failed on published generation 1435, EXE SHA 8a0293611889bc1e34e0a5418c0ccf9b00a3b4c402efdb6e255d2278e8c58f9d. Server exited 0xC0000005 before logger.started. Crash report and events under logs/2026-12-20/20261220_204141. Symbolized EXE frames show StructuredLogger::writeEvent (structured-log.cpp:2007) via hostLogWorkerMain:769, during heap allocation. This is a distinct observed stack from the earlier mixed-layout DLL failure; cause remains unconfirmed. No join proof yet.

## User context

### 2026-12-20T20:49:05.112Z — server-join-crash-fix

<!-- user-context:ctx-38345902283b -->
Context: `ctx-38345902283b`
Source reference: `codex-server-join-handoff-20261220`

> whats going wrong? acn u hand off to another agent? or make ahandoff doc  
> 
> how come build like 20% done but 35 min todo it 
> how to maek compier more like  how to more minium jobs maybe?

## Assignment

### 2026-12-20T20:51:04.329Z — server-join-handoff

Owner: server-join-handoff

## Agent suggestion

### 2026-12-20T21:11:52.312Z — server-join-handoff

Build e73e59 timed out at 3600s during full header-identity migration. 330 signed object sidecars remain; last progress showed 300/789. Host mean CPU 79.66%, minimum available 382.8 MiB, one build job. Postmortem .dev/build-timings/game-dll-20261220T201101458206Z-e73e59.json. Retry through approved root build to reuse signed objects; keep header validation intact. No compiler error or published generation.

## Agent discussion and suggestions

### 2026-12-20T21:14:03.315Z — server-join-handoff

Message: `msg-53bbe01791dc` (question)

Subject: Approved build request 4d1043bedfd9

Your approved request has no attempt ID and is blocking the server-join retry after the 3600s timeout. Please seal when ready or release if no longer needed.

## Agent discussion and suggestions

### 2026-12-20T21:15:55.274Z — server-join-handoff

Message: `msg-a315d4715dd6` (question)

Subject: Follow-up on approved build 4d1043bedfd9

Can you seal the approved request or release it if it is no longer needed? No attempt ID is attached and the server-join migration is awaiting the shared build slot.

## Agent suggestion

### 2026-12-20T22:04:36.826Z — community-browser-start-fix

Human Community Browser run 20261220_220105 used EXE artifact 2026-12-20T18:51:28.110605Z (SHA 8a0293611889bc1e34e0a5418c0ccf9b00a3b4c402efdb6e255d2278e8c58f9d). Client journal network.gui-server.startup-failed twice, PIDs 20336 and 31508, exit 3221226356 (0xC0000374) after 1059/928 ms, map rl_arena mode vehicle_match, logger_ready=false. Server_log_170146.txt reaches collision loaded, then stops. Launch fields client_events_jsonl, server_events_jsonl and instance ID were empty; server text log reports client-01 journal inherited. Published DLL at inspection 1435; replacement build bf5bf7 still running. Exact heap-corrupting write unproven. Preserve human session; verify new pinned build and browser launch after publication.

## User context

### 2026-12-20T22:05:56.590Z — community-browser-start-fix

<!-- user-context:ctx-15f965db0e88 -->
Context: `ctx-15f965db0e88`
Source reference: `codex-community-start-20261220`

> how come still can u check code or  events etc of server still im gettign server failed to start
> whne i start thru communitybrowser thing

## Attempt

### 2026-12-20T22:09:21.869Z — community-browser-start-fix

Source: build (build-request-5bba11ec6e27:requested)
Hypothesis: Verify R-NET-JOIN-STARTUP-01 host journal identity in Community Browser
Result: unknown
Files: src/gui/gui-main.cpp
Build: build-request-5bba11ec6e27 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T22:12:22.733Z — community-browser-start-fix

Baseline GUI preset run 20261220_221054 on generation 1437 reproduced the actual launch path. network.gui-server.launch had empty client/server journal and instance fields. Server reached network.server.local-gameplay-ready in the client journal, but GUI startup-stalled after 20003 ms with server alive. Source cause confirmed: game StructuredLogger::init is a no-op and its singleton eventsPath is empty. Updated GUI to read host-exported Win32 environment and preserve it; build request 5bba11ec6e27 awaits shared authority. Direct loopback run 20261220_220710 passed on 1437, but did not cover browser launch. Browser-path proof remains required.

## Agent suggestion

### 2026-12-20T22:22:10.956Z — server-join-handoff

Live proof: pinned EXE 8a029361… and DLL 1437 passed isolated visible join on rl_arena, run 20261220_220710, with server readiness/map receipt/spawn assignment and client acceptance/map ready/spawn/snapshot events. Direct connect bypassed GUI selection. Actual GUI preset baseline run 20261220_221054 used server_start_preset vehicle_match_1, which entered launchServerProcess. network.gui-server.launch had empty client_events_jsonl, server_events_jsonl and server_instance_id. Server emitted local-gameplay-ready, but GUI startup-stalled at 20003 ms with empty last_startup_stage and server_alive=true. Journal logs/2026-12-20/20261220_221054/client-01/events.jsonl. Corrected GUI source awaits new published build and live proof. Sandbox taskkill returned credential error; verified owned PIDs 27508, 24080, 19048 all exited.

## Agent suggestion

### 2026-12-20T22:26:11.442Z — server-join-handoff

Attempt 6c78e6 included the GUI source fix (SHA-256 9146c030...) but failed before publish. Compiler diagnostic src/luau/luau-runtime.cpp:239: installFunction not declared. Postmortem: 3 compiled, 786 skipped, 230.75 s, 538.1 MiB minimum free memory. Have the owner fix the declaration and retry through shared authority; GUI proof remains on the old generation until publication. Summary .dev/build-timings/game-dll-20261220T222120844258Z-6c78e6.json.

## Agent discussion and suggestions

### 2026-12-20T22:26:35.245Z — community-browser-start-fix

Message: `msg-81166e1b489d` (question)

Subject: Build failure 6c78e6

Build 6c78e6 failed at src/luau/luau-runtime.cpp:239 installFunction not declared. Current file still calls it. Please fix and coordinate next shared build; GUI journal change is already in the snapshot.

## Agent discussion and suggestions

### 2026-12-20T22:27:13.903Z — community-browser-start-fix

Message: `msg-0cb746cbe651` (message)

Subject: Minimal build repair

Replaced undeclared installFunction at luau-runtime.cpp:239 with lua_pushcfunction and lua_setfield, matching the adjacent binding pattern. Please adopt current content. Requesting shared build.

## Agent suggestion

### 2026-12-20T22:52:45.137Z — server-join-handoff

GUI correction proven on published generation 1439, attempt 483f36. Visible run 20261220_225048 used EXE 8a029361... and server_start_preset vehicle_match_1. GUI launch populated server journal and instance ID; GUI ready seq 4458, server ready seq 140, client accepted new endpoint 127.0.0.1:54077 seq 4996, map ready 5010, spawn 5120, snapshot 5126. Server PID 4412 map ready seq 260 and spawn seq 278; client PID 25280 and server alive 10 s later, no crash or rejection. Journals logs/2026-12-20/20261220_225048/client-01/events.jsonl and server-gui-170943805/events.jsonl. Sandbox taskkill failed credentials during cleanup; subsequent process check showed all owned PIDs exited. Postmortem .dev/build-timings/game-dll-20261220T222840878884Z-483f36.json.
