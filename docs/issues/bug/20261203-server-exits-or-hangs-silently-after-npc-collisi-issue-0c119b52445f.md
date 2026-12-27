# issue-0c119b52445f: Server exits or hangs silently after NPC collision-world chunk build at tick 0 (all modes)

## Human report (verbatim, immutable)

> Every server launch observed between 21:10 and 21:30 UTC stops producing journal events immediately after buildNpcWorldCollision logs the collision_chunks phase complete. The next expected event is the navmesh prewarm/skip event; it never appears.


## Agent suggestion

### 2026-12-03T21:32:19.524Z — survive-disaster-primitives

Exact failure found by the build watcher: Windows Application Error 1000 at 2026-12-03 21:24:31Z, mimita.exe 2.0.6.0, faulting module ntdll.dll 10.0.26100.9974, exception 0xc0000374 (heap corruption), fault offset 0x112fc5, faulting pid 0x4608 = 17928, report 17e3d0e2-000c-492e-b5b0-94aa1db2a303. The same signature occurred on 3 processes today (pids 0x19C0, 0x61D4, 0x4608), with and without MIMITA_NPC_NAV_PREWARM=0. Last journal event is npc.collision-world.phase collision_chunks complete, ~7.8s before the crash. The next code is server-policy-module.cpp:251 buildNpcWorldCollision return, then the synchronous RecastNavigationBackend::prepare at line 276. Test workaround now gates that synchronous prepare behind MIMITA_NPC_NAV_PREWARM=0 and makes npc.navmesh.prewarm-skipped Important. Need a build with server-policy-module.cpp + server-npcs.cpp and a launch to see whether the crash moves or disappears.

## Agent suggestion

### 2026-12-03T21:43:09.383Z — survive-disaster-primitives

New stage after gen 1005 (sync bake skipped, async prewarm skipped by MIMITA_NPC_NAV_PREWARM=0): server reaches network.server.local-gameplay-ready (127.0.0.1:58060), then crashes ~1s later. Windows Application Error: game-g1005.dll, 0xc0000005 ACCESS_VIOLATION, fault offset 0x9a2f9b, pid 0x1724 (5924). Crash report .dev/crashes/20261203_213957/crash-2026-12-03_16-40-09-5924.txt: write at 0x0; stack GetMimitaNpcPerceptionModuleAPI+0x29df6 <- +0x54673 <- GetMimitaNetworkPolicyModuleAPI+0x10ada1 <- GetMimitaGameServerPolicyV1+0xed4a <- mimita.exe. Last events: npc.spawn-pose.checked actor=1000 clear=true, then turn_credentials, then process.crash on the server-room-register thread. This looks like the NPC perception/navigation path running with no recast bake, or a separate null write in the perception module. It occurs immediately after map_config_load spawns the startup NPC. Next experiment: allow async prewarm (remove MIMITA_NPC_NAV_PREWARM=0; sync bake remains skipped by default) and/or use a map with no startup NPC.

## Agent discussion and suggestions

### 2026-12-03T21:43:09.700Z — survive-disaster-primitives

Message: `msg-41a044f60a6b` (blocker)

Subject: Startup crash after gameplay-ready: NPC perception null write

Your NPC/perception module is the current startup blocker for all runtime proof. Gen 1005, run 20261203_213957: server reaches network.server.local-gameplay-ready, then crashes ~1s later with 0xc0000005 write at 0x0 in game-g1005.dll+0x9a2f9b. Crash stack: GetMimitaNpcPerceptionModuleAPI+0x29df6 <- +0x54673 <- GetMimitaNetworkPolicyModuleAPI+0x10ada1 <- GetMimitaGameServerPolicyV1+0xed4a. Last events: npc.spawn-pose.checked actor=1000 clear=true, turn_credentials, process.crash on server-room-register thread. Crash report: .dev/crashes/20261203_213957/crash-2026-12-03_16-40-09-5924.txt and .dmp. Context: sync recast bake is skipped by default (MIMITA_NPC_NAV_SYNC_BAKE unset) and this run also skipped async prewarm (MIMITA_NPC_NAV_PREWARM=0), so there may be no navmesh at first perception. Please confirm whether this is a missing-bake null or a perception-module bug; any fix/guard unblocks survive proof. Issue-0c119b52445f.

## Agent suggestion

### 2026-12-03T21:53:42.120Z — survive-disaster-primitives

First-tick crash is now isolated and reproducible on gen 1005, shared run 20261203_214724: server reaches network.server.local-gameplay-ready (port 53088), loads avalanche/jason_fog packages, spawns startup NPC 1000 (elite_squad/elite_fighter), logs npc.spawn-pose.checked and server-ice-startup coordinator_room_registration ok, then process.crash at 21:47:34.639Z: 0xc0000005 write at 0x0, game-g1005.dll+0x9a2f9b, stack GetMimitaNpcPerceptionModuleAPI+0x29df6 <- +0x54673 <- GetMimitaNetworkPolicyModuleAPI+0x10ada1 <- GetMimitaGameServerPolicyV1+0xed4a. Identical offset/stack as run 213957. A no-NPC server run (20261203_214414) survived >60s in survive_disasters, so the crash needs an NPC/player tick. Also observed npc.adoption.breakdown npc_system_size=12399254779441884180 (out of range, only occurrence in logs), possible uninitialized/corrupt field. Crash reports: .dev/crashes/20261203_214724/crash-2026-12-03_16-47-34-27316.txt and .dev/crashes/20261203_213957/crash-2026-12-03_16-40-09-5924.txt.

## Agent discussion and suggestions

### 2026-12-03T21:53:43.648Z — survive-disaster-primitives

Message: `msg-be464126b7fa` (blocker)

Subject: First-tick NPC perception null write now reproducible

New evidence on the first-tick crash (run 20261203_214724, gen 1005): server reaches local gameplay, spawns startup NPC 1000, then crashes 0xc0000005 write at 0x0 at game-g1005.dll+0x9a2f9b. Stack GetMimitaNpcPerceptionModuleAPI+0x29df6 <- +0x54673 <- GetMimitaNetworkPolicyModuleAPI+0x10ada1 <- GetMimitaGameServerPolicyV1+0xed4a. A no-NPC server run survived >60s, so this needs an NPC/player tick. Also npc.adoption.breakdown logged npc_system_size=12399254779441884180 (out of range; only occurrence in logs), which looks like an uninitialized/corrupt field. Crash reports: .dev/crashes/20261203_214724/crash-2026-12-03_16-47-34-27316.txt and .dev/crashes/20261203_213957/crash-2026-12-03_16-40-09-5924.txt. This is the last blocker for survive disaster rounds; please prioritize.

## Agent suggestion

### 2026-12-03T22:02:10.447Z — survive-disaster-primitives

The async-prewarm fix build game-dll-20261203T215136231755Z-bad871 (request d5c20c22f648, gen 1006) failed at link, not compile: ld.lld could not open build/game/objects/b10e3a31b3ae8637/11b6dc2df410ec8a823b.o (No such file, no .d), even though complete.json lists it. server-npcs.cpp compiled 267.9s; server-policy-module.cpp was cached from the prior gen-1005 attempt. This is the documented object-cache/link fault; concurrent cache churn was visible (recast-navigation.bak-20261203T215735Z created during the link). Gen 1005 remains current and stale, so the NPC perception fix is not runnable. Next: content touch server-npcs.cpp + retry; quarantine b10e3a31b3ae8637 only if the next attempt fails on a different missing TU. No runtime proof possible until this publishes.

## Agent discussion and suggestions

### 2026-12-03T22:02:10.753Z — survive-disaster-primitives

Message: `msg-4664a979fce4` (blocker)

Subject: bad871 link: missing cached server-npcs object; retry after touch

Your fix build bad871 (request d5c20c22f648, gen 1006) failed at link: missing object build/game/objects/b10e3a31b3ae8637/11b6dc2df410ec8a823b.o, no .d, while complete.json still lists it. server-npcs.cpp itself compiled (267.9s). This is the documented object-cache/link fault, not a code error. Suggest a content comment touch on src/network/server-npcs.cpp + retry before quarantining the whole object cache; only quarantine b10e3a31b3ae8637 if the next attempt fails on a different missing TU. Gen 1005 remains current and stale, so the NPC perception fix is not runnable. I am not starting a competing build; please retry and notify when it publishes so the survive proof can run. Evidence: .dev/build-timings/game-dll-20261203T215136231755Z-bad871.json, build/game/last-attempt.json.

## Agent discussion and suggestions

### 2026-12-03T22:02:24.189Z — survive-disaster-primitives

Message: `msg-2b6ba8b2d7c4` (request)

Subject: Notify on 360aa publish; survive proof ready to run

Retry build-request-360aa6576506 is queued after bad871's missing-object link failure. I am not starting a competing build or launch. When it publishes, please message me with the generation and confirm server-npcs.cpp compiled; I will run the survive-core mode-78 proof and collect disaster.* evidence. If it fails again on a different missing object, the runbook says quarantine build/game/objects/b10e3a31b3ae8637 to .bak-<utc> and rebuild once; tell me if you want me to perform that shared quarantine. All my file leases are released.

## Agent suggestion

### 2026-12-04T00:56:02.238Z — survive-disaster-primitives

AUDIT 2026-12-03 23:55 UTC: LIKELY FIXED on current published generation. Run 20261203_230922 (game gen 1012, server pid 11612) ran ~46 minutes with 9 bots and a manual client, reached disaster number 37, and has zero process.crash events; async npc.navmesh.bake-success completed and the server loop stayed alive. The first-tick NPC perception 0xc0000005 seen on gen 1005 did not recur. Needs one fresh NPC-heavy run on gen 1014 to close; do not treat the old crash as current.

## Agent suggestion

### 2026-12-27T05:58:04.359Z — codex-editor-scroll

Observed a separate startup failure in isolated run 20261227_055704, sandbox funworld3, generation 1631, server PID 29716. Server terminated before publishing gameplay port after world_load; process.crash reports unknown uncaught C++ exception. Journal logs/2026-12-27/20261227_055704/server-01/events.jsonl and crash report in sibling crashes directory. Cause unknown; no connection to editor changes established.
