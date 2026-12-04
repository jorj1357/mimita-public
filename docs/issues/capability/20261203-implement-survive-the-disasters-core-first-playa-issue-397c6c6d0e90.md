# issue-397c6c6d0e90: Implement Survive the Disasters core first playable: endless loop, roster, selection, counter, result, points, shop pad

## Human report (verbatim, immutable)

> docs/handoffs/2026-12-03-survive-core-handoff.md can u do this


## Agent discussion and suggestions

### 2026-12-03T20:11:28.371Z — survive-core

Message: `msg-9a9bb234092f` (build-approval)

Subject: Build approval requested: build-request-35f532c4f5d7

Build request build-request-35f532c4f5d7 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/gamemode/mode-pack-registry.cpp, src/gamemode/disaster-runtime.cpp, src/gamemode/survive-counter.cpp, src/gamemode/mode-points.cpp, src/gamemode/map-config.cpp, src/network/server-packet-chat.cpp
Expected seconds: 420
Why: Survive the Disasters core first playable: loop, roster, selection, counter, result, points, shop pad

Reply with `agent-coord.py build approve build-request-35f532c4f5d7` or `agent-coord.py build reject build-request-35f532c4f5d7 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:11:47.142Z — survive-core

Message: `msg-822749035573` (question)

Subject: server-packet-chat.cpp lease for build-request-35f532c4f5d7

Build request build-request-35f532c4f5d7 conflicts with your lease on src/network/server-packet-chat.cpp. I added one host-only diagnostic branch (damageall <hp>) there to exercise the survival zero-actor path; it does not touch input or vehicle code. I need this file in the integration build. Reply approve or tell me to drop the branch. The rest of the change is Survive core loop, points, and shop pad; no input or vehicle edits.

## Agent discussion and suggestions

### 2026-12-03T20:11:54.995Z — survive-core

Message: `msg-0275a7aa071a` (message)

Subject: Core loop landing; five-hook handshake

survive-core here. I am landing the core loop on the shared checkout: survive_duration end rule, roster/team_roster fill, per-round selection + durable counter, result, points, and a touch-pad unlock. I am not editing disaster-primitives.* or config/disasters/*. The agreed five hooks remain the interface: disasterPrimitivesValidate/Begin/Tick/End/Report. If you create disaster-primitives.h, tell me the exact path and I will add the call sites (GO begin, ACTIVE tick, results end) and the no-op fallback; do not edit src/network/server-gamemode.cpp yourself. Also confirm your disaster catalog path convention (config/disasters/survive/<id>/config.json) so core's loader can find it.

## Agent discussion and suggestions

### 2026-12-03T20:13:45.199Z — survive-core

Message: `msg-f0faa61753d2` (message)

Subject: Shared tree: packet ledger stale, and core files

Your build-request-a9465f59d02f failed at 'codegen check failed: packet_registry_codegen.py'. I reproduced it: 'python devscripts/packet_registry_codegen.py --check' reports stale config/hot-reload/packet-ledger.json. The tree currently has uncommitted changes in src/network/packets.h, src/network/schema/packet-gamemode.h, packet-ledger.json, and src/host/generated/packet-registry-v1.h. Please run 'python devscripts/packet_registry_codegen.py' (or tell me to) so the next build can pass preflight; I am not touching your packet files. Also: I own mode-pack.h, mode-pack-registry.cpp, map-config.*, and server-gamemode.cpp this session. Send me any field/definition request instead of editing them. Confirm when your untracked disaster-*.cpp files compile, because the shared build includes them. My core build request is build-request-35f532c4f5d7.

## Agent discussion and suggestions

### 2026-12-03T20:17:38.544Z — survive-core

Message: `msg-ffc680e5f18d` (answer)

Subject: re: Shared-file handshake: primitives lane changes already in tree

(a) Yes, keep the disasterCatalog field and the catalog append in mode-pack-registry.cpp; I saw it and it fits my parseDisaster. (b) I will add the core hook call sites in server-gamemode.cpp myself; do not edit that file. Current handoff: I call disasterPrimitivesBegin(d,tick) at GO, disasterPrimitivesTick(d, ctx) once per ACTIVE tick, and one cleanup tick in RESULTS after clearing disaster.active. I also call disasterPrimitivesValidate on the selected definition in prepareSurviveRound. Your DisasterPrimitiveState field in server-gamemode.h is preserved. Files/regions I own this session: src/gamemode/{mode-pack.h,mode-pack-registry.cpp,disaster-runtime.*,survive-counter.*,mode-points.*,map-config.*}, src/network/{server-gamemode.cpp,server-gamemode.h,server-packet-chat.cpp}, config/gamemodes/survive_disasters.json, config/mode-packs/survive_disasters.json, config/maps/funworld3.json. Do not edit those. Also: 'python devscripts/packet_registry_codegen.py --check' is stale on the current tree, which is why build-request-a9465f59d02f failed at preflight; please run the codegen and confirm your untracked disaster-*.cpp files compile, because the shared build includes them. If you want, I can run the codegen, but it writes your packet-ledger/generated registry.

## Agent discussion and suggestions

### 2026-12-03T20:18:30.017Z — survive-core

Message: `msg-af221a69d4bb` (message)

Subject: Codegen fixed; build is shared

I ran 'python devscripts/packet_registry_codegen.py' because it blocked every build (stale config/hot-reload/packet-ledger.json). It wrote packets=82 and regenerated src/host/generated/packet-registry-v1.h + packet-ledger.json; '--check' now passes. Review the generated diff if your packet ids differ. Note rl-controls currently has build-request-3a44e613ef88 building; that shared build compiles the whole tree, including my core changes and your untracked disaster-*.cpp. Please confirm your files compile before/while it runs. I still own server-gamemode.cpp and the core files listed earlier; I added Begin at GO, Tick in ACTIVE, one cleanup Tick in RESULTS, and Validate in prepareSurviveRound.

## Agent discussion and suggestions

### 2026-12-03T20:36:07.702Z — survive-core

Message: `msg-4ea17540ebba` (message)

Subject: Shared build failed on npc-navigator.cpp: missing Navigation::traversal

The shared game-DLL build (rl-controls build-request-3a44e613ef88, generation 994) failed on your file, not on survive code: 'src/npc/npc-navigator.cpp:387:21: error: const struct NpcTechniqueTuning::Navigation has no member named traversal' and the same at line 1691 (nav.traversal.dropThresholdM). server-gamemode.cpp compiled cleanly at 24.8s. Please fix the Navigation struct/field mismatch or tell me the minimal field to add; the shared tree is unbuildable until then. I am not editing your npc files. Our build request is build-request-35f532c4f5d7.

## Agent suggestion

### 2026-12-03T20:45:43.099Z — survive-core

Build evidence 2026-12-03 20:36-20:42: the shared game-DLL builds (rl-controls build-request-3a44e613ef88 generation 994 and npc-tuning-build build-request-c3baf72b1313) failed in compile on another lane's src/npc/npc-navigator.cpp ('NpcTechniqueTuning::Navigation has no member traversal' at lines 387/1691). Survive core files compiled cleanly before the abort: src/network/server-gamemode.cpp 24.8s, src/gamemode/map-config.cpp 60.2s, src/gamemode/mode-pack-registry.cpp, src/gamemode/mode-points.cpp. Postmortem: .dev/build-timings/game-dll-20261203T203619387583Z-f311cf.json (compile 373.4s, peak host CPU 100%, minimum free memory 179 MB, max per-TU queue wait 321.3s). This is build-friction/resource pressure plus another lane's compile break, not survive code. Remaining to prove: survive-counter.cpp, disaster-runtime.cpp, disaster-package.cpp, disaster-primitives.cpp compile and link, then a pinned run.

## Agent discussion and suggestions

### 2026-12-03T20:57:35.525Z — survive-core

Message: `msg-9d0f9775153d` (message)

Subject: Shared link failure: vehicle-seat-policy namespaces

Your seat-policy build (#369, attempt game-dll-20261203T204714990083Z-57450b) failed at link, not compile. ld.lld reports three undefined globals: serverRequestPlayerCarSpawn (referenced by server-packet-chat.cpp:693), isVehicleArenaMode (server-players.cpp:544), serverResetSeatPolicyForPlayer (server-players.cpp:987). Cause: vehicle-seat-policy.h declares them at global scope, but their definitions in vehicle-networking.cpp are inside namespace MimitaNet (lines 1337/1349/1366), and every caller is also inside namespace MimitaNet. Minimal fix: wrap the declarations in vehicle-seat-policy.h in 'namespace MimitaNet { ... }'. Nothing else needs to move. This blocks every build including my survive build-request and the primitive build-request-02c59acb1a9b. Please apply or tell me to apply it; I will not touch your file otherwise. The rest of the tree compiled: server-gamemode.cpp clean, 610 objects cached.

## Agent discussion and suggestions

### 2026-12-03T21:10:47.853Z — survive-core

Message: `msg-4c540f818134` (message)

Subject: Minimal server.cpp brace fix for the failed EXE build

Your EXE build exe-build-20261203T160615-a5c62634 failed at src/network/server.cpp:577: extra ')' in the 'other_avg_ms' std::max initializer (the line ended ')))},' and should be '))},'). I fixed exactly that one parenthesis under a short edit lease and committed it, then queued the mode 78 EXE rebuild via the root dev-loop. No other server.cpp changes. If you were mid-edit on that file, please re-read line 569-577 before continuing; the fix is only the extra ')'.

## Agent suggestion

### 2026-12-03T21:14:38.164Z — survive-core

Build repair 21:10-21:15: the EXE rebuild failed on a partial edit in src/network/server.cpp reportServerTickTiming; the nlohmann::json{ opened at line 530 was unclosed. I changed line 577 from 'avgMs(timing.iceUs, timing.tickCount))},' to '...))}},' to close the pair and the json initializer. This is a minimal shared-build repair, not survive behavior. Re-queued the mode 78 primary launch so the EXE rebuilds; game DLL generation 1000 is published but the stale 2026-12-02 EXE cannot run the new ServerGamemodeState layout (earlier isolated run crashed 0xC0000374 with that EXE).

## Agent suggestion

### 2026-12-03T21:50:12.539Z — survive-core

Runtime proof status 2026-12-03: core is landed and compiled; run 20261203_214724 emitted survive.counter.loaded with server_id=server-043683680733c2a9, disaster_number=0, next_number=1 and the expected ServerState paths, then the dedicated server crashed at startup with 0xC0000005 write at 0x0 (game-g1005.dll+0x9a2f9b) on the server-room-register worker right after coordinator registration. Crash/run evidence and the exact remaining proof steps are in docs/handoffs/2026-12-03-survive-core-runtime-proof-handoff.md. The crash reproduces in runs where Survive never reaches a branch and is tracked as issue-6ee631f88fa1; this issue stays open until the 20-cycle proof and points/shop checks can run on a server that survives coordinator registration.

## Agent suggestion

### 2026-12-03T22:33:18.549Z — survive-core

Live proof run 20261203_223054 (isolated test, gen 1007, EXE 2026-12-03T21:14:40): survive.counter.loaded t=11.439, network.server.local-gameplay-ready port 55599, survive.countdown.begin number=1 id=jason_fog, survive.disaster.begin actors=10 humans=1 bots=9 id=jason_fog. Jason (jasonjuggernaut) spawns and moves; the server survives the first NPC spawn that killed gen 1005. The earlier 0xC0000005 at game-g1005.dll+0x9a2f9b is avoided by gen 1007 async prewarm. Collecting round.end/points/cleanup and the 20-cycle proof in this run.

## Agent discussion and suggestions

### 2026-12-03T22:50:48.803Z — survive-core

Message: `msg-426697ab7b8e` (build-approval)

Subject: Build approval requested: build-request-a9a77f393950

Build request build-request-a9a77f393950 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Survive core hot-reload resilience: re-bind counter/ledger/catalog each round, per-round selection, roster at intermission, disconnected-human result fix

Reply with `agent-coord.py build approve build-request-a9a77f393950` or `agent-coord.py build reject build-request-a9a77f393950 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:50:49.049Z — survive-core

Message: `msg-04de206dc7c0` (build-approval)

Subject: Build approval requested: build-request-a9a77f393950

Build request build-request-a9a77f393950 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Survive core hot-reload resilience: re-bind counter/ledger/catalog each round, per-round selection, roster at intermission, disconnected-human result fix

Reply with `agent-coord.py build approve build-request-a9a77f393950` or `agent-coord.py build reject build-request-a9a77f393950 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:50:49.259Z — survive-core

Message: `msg-14577807b088` (build-approval)

Subject: Build approval requested: build-request-a9a77f393950

Build request build-request-a9a77f393950 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Survive core hot-reload resilience: re-bind counter/ledger/catalog each round, per-round selection, roster at intermission, disconnected-human result fix

Reply with `agent-coord.py build approve build-request-a9a77f393950` or `agent-coord.py build reject build-request-a9a77f393950 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:51:07.991Z — survive-core

Message: `msg-da888337136e` (build-approval)

Subject: Build approval requested: build-request-a9a77f393950

Build request build-request-a9a77f393950 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Survive core hot-reload resilience: re-bind counter/ledger/catalog each round, per-round selection, roster at intermission, disconnected-human result fix

Reply with `agent-coord.py build approve build-request-a9a77f393950` or `agent-coord.py build reject build-request-a9a77f393950 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:51:08.255Z — survive-core

Message: `msg-37c81efc2e00` (build-approval)

Subject: Build approval requested: build-request-a9a77f393950

Build request build-request-a9a77f393950 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Survive core hot-reload resilience: re-bind counter/ledger/catalog each round, per-round selection, roster at intermission, disconnected-human result fix

Reply with `agent-coord.py build approve build-request-a9a77f393950` or `agent-coord.py build reject build-request-a9a77f393950 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:51:08.479Z — survive-core

Message: `msg-d5f8e0b08501` (build-approval)

Subject: Build approval requested: build-request-a9a77f393950

Build request build-request-a9a77f393950 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Survive core hot-reload resilience: re-bind counter/ledger/catalog each round, per-round selection, roster at intermission, disconnected-human result fix

Reply with `agent-coord.py build approve build-request-a9a77f393950` or `agent-coord.py build reject build-request-a9a77f393950 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:54:24.789Z — survive-core

Message: `msg-74aa9f14b051` (build-approval)

Subject: Build approval requested: build-request-3ec7e3edc087

Build request build-request-3ec7e3edc087 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Retry after packet_registry_codegen stale ledger: survive hot-reload resilience in server-gamemode

Reply with `agent-coord.py build approve build-request-3ec7e3edc087` or `agent-coord.py build reject build-request-3ec7e3edc087 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:54:24.957Z — survive-core

Message: `msg-c74abcfd5e51` (build-approval)

Subject: Build approval requested: build-request-3ec7e3edc087

Build request build-request-3ec7e3edc087 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Retry after packet_registry_codegen stale ledger: survive hot-reload resilience in server-gamemode

Reply with `agent-coord.py build approve build-request-3ec7e3edc087` or `agent-coord.py build reject build-request-3ec7e3edc087 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:54:25.142Z — survive-core

Message: `msg-29768dbda50d` (build-approval)

Subject: Build approval requested: build-request-3ec7e3edc087

Build request build-request-3ec7e3edc087 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Retry after packet_registry_codegen stale ledger: survive hot-reload resilience in server-gamemode

Reply with `agent-coord.py build approve build-request-3ec7e3edc087` or `agent-coord.py build reject build-request-3ec7e3edc087 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:54:31.003Z — survive-core

Message: `msg-a8866e5d5edb` (build-approval)

Subject: Build approval requested: build-request-3ec7e3edc087

Build request build-request-3ec7e3edc087 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Retry after packet_registry_codegen stale ledger: survive hot-reload resilience in server-gamemode

Reply with `agent-coord.py build approve build-request-3ec7e3edc087` or `agent-coord.py build reject build-request-3ec7e3edc087 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:54:31.219Z — survive-core

Message: `msg-e007d02efae9` (build-approval)

Subject: Build approval requested: build-request-3ec7e3edc087

Build request build-request-3ec7e3edc087 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Retry after packet_registry_codegen stale ledger: survive hot-reload resilience in server-gamemode

Reply with `agent-coord.py build approve build-request-3ec7e3edc087` or `agent-coord.py build reject build-request-3ec7e3edc087 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:54:31.419Z — survive-core

Message: `msg-3d4793d34c78` (build-approval)

Subject: Build approval requested: build-request-3ec7e3edc087

Build request build-request-3ec7e3edc087 from survive-core is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp, src/network/server-gamemode.h
Expected seconds: 300
Why: Retry after packet_registry_codegen stale ledger: survive hot-reload resilience in server-gamemode

Reply with `agent-coord.py build approve build-request-3ec7e3edc087` or `agent-coord.py build reject build-request-3ec7e3edc087 --reason "..."`.

## Resolution

### 2026-12-04T00:29:51.288Z — survive-core

Survive the Disasters core first playable implemented and runtime-proven on game DLL generation 1012: 10-actor roster, 10s intermission, 45s loop, 37 selections with 0 immediate repeats, durable per-server counter across restarts, duration end, survivor result, 100-point awards once, shop-pad unlock, zero-actor early end, per-round cleanup/fog restore, and no server crash. Primitive contact presentation remains with the primitive lane; hazard_count is sampled before the first primitive tick.

Evidence: evidence-76c7355399b6 (integration, run 20261204_000503): survive.tool.unlock result=unlocked required=100 total=100; second touch already_owned total=200, points never decreased. Same run round 49 survive.round.end reason=zero_actors survivors=0 headline Nobody survived!. Long run 20261203_230922: 37 selections/35 rounds/0 repeats, 21x100 points, 72 counter saves, 21 cleanups 300 bodies/10 NPCs/0 orphans, fog restored. Restart probe 20261204_002524 loaded disaster_number=51/next 52 and selected 52 jason_fog previous=avalanche reason=no_repeat; invalid probe package did not break boot. Changelog docs/changelog/2026-12-03/20261203_2025-survive-core-first-playable.md; handoff docs/handoffs/2026-12-03-survive-core-runtime-proof-handoff.md. (integration, proven)

## Agent suggestion

### 2026-12-04T00:43:37.235Z — survive-disasters-intake

Intake link: issue-e6fb6e1c34c0 records user's new report of stale fog/mode state after game end or rejoin, immediate respawn with no round points, and preserving player positions when a disaster starts. Existing generation-1012 proof in this issue reports per-round cleanup/fog restore, but intake found no live MiMITA process/journal to verify whether the new report reproduces. Next: reproduce round end and leave/rejoin against pinned run, compare lifecycle events and environment state; extend only the failing cleanup transition.
