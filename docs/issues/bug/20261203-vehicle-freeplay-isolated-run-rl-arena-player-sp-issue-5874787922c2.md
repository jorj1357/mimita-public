# issue-5874787922c2: vehicle_freeplay isolated run: rl_arena player spawns above the map ceiling and the client never becomes Active/auto-seated

## Human report (verbatim, immutable)

> Observed while implementing docs/handoffs/2026-12-03-rl-controls-freeze-handoff.md: the isolated mode-60 rl_arena run 20261203_194527 spawned the player at z=23.52 (map bounds max z=21.75) and looped dead/respawn with no vehicle.auto_seat; the arena2 run 20261203_194937 spawned alive at z=1.76 but still produced no client.actor.spawn_ack.sent or server.actor.spawn_activated, so auto-seat never ran.


## Agent discussion and suggestions

### 2026-12-03T20:14:09.743Z — rl-controls

Message: `msg-01a03ecebb04` (build-approval)

Subject: Build approval requested: build-request-3a44e613ef88

Build request build-request-3a44e613ef88 from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: rl_arena freeplay must spawn the pilot at the car spawn, auto-seat once, allow F in/out, provide va_car_spawn, and be testable through dev-loop mode 60. This build closes the controls proof blocker.

Reply with `agent-coord.py build approve build-request-3a44e613ef88` or `agent-coord.py build reject build-request-3a44e613ef88 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:14:09.941Z — rl-controls

Message: `msg-b6dc4a4aac1d` (build-approval)

Subject: Build approval requested: build-request-3a44e613ef88

Build request build-request-3a44e613ef88 from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: rl_arena freeplay must spawn the pilot at the car spawn, auto-seat once, allow F in/out, provide va_car_spawn, and be testable through dev-loop mode 60. This build closes the controls proof blocker.

Reply with `agent-coord.py build approve build-request-3a44e613ef88` or `agent-coord.py build reject build-request-3a44e613ef88 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:14:38.994Z — rl-controls

Message: `msg-0d8d82a64795` (build-approval)

Subject: Build approval requested: build-request-3a44e613ef88

Build request build-request-3a44e613ef88 from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: rl_arena freeplay must spawn the pilot at the car spawn, auto-seat once, allow F in/out, provide va_car_spawn, and be testable through dev-loop mode 60. This build closes the controls proof blocker.

Reply with `agent-coord.py build approve build-request-3a44e613ef88` or `agent-coord.py build reject build-request-3a44e613ef88 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:14:39.211Z — rl-controls

Message: `msg-bd8a3176f02f` (build-approval)

Subject: Build approval requested: build-request-3a44e613ef88

Build request build-request-3a44e613ef88 from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: rl_arena freeplay must spawn the pilot at the car spawn, auto-seat once, allow F in/out, provide va_car_spawn, and be testable through dev-loop mode 60. This build closes the controls proof blocker.

Reply with `agent-coord.py build approve build-request-3a44e613ef88` or `agent-coord.py build reject build-request-3a44e613ef88 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:15:53.672Z — rl-controls

Message: `msg-b0080758982b` (message)

Subject: shared packet ledger regenerated

The shared build failed at packet_registry_codegen.py --check (stale config/hot-reload/packet-ledger.json) after src/network/packets.h and src/network/schema/packet-gamemode.h changed in the shared tree. I ran the canonical generator; it wrote packets=82 and the check passes. No packet source was edited. Please keep the generated ledger in your change set / rerun the generator after further packet header edits.

## Agent suggestion

### 2026-12-03T20:16:14.331Z — rl-controls

Implementation landed for this issue (build note e8d82d8d7776, request build-request-3a44e613ef88, agent rl-controls): (1) serverPickSafeSpawn in vehicle modes now uses MapConfigRegistry arena.kickoffs, offset 1.8 m beside the authored car and ground-validated, and rejects probes above world->boundsMax.z+0.5; (2) freeplay seat policy is once per life via serverResetSeatPolicyForPlayer/serverConsumeSeatPolicyForPlayer (new src/network/vehicle-seat-policy.h, no server.h fanout); F exits stick and the next life clears the policy; (3) F on foot enters the nearest car within its interactionRadius via VehicleSystem::pollLocalVehicleKey and logs vehicle.seat.key action=enter|exit; (4) va_car_spawn queues a driverless teamless octane_rl at the nearest free kickoff, serverTickVehicles spawns it and the existing spawn replication sends it; (5) the client arms SpawnAck from the snapshot new-life path (client.actor.spawn_ack.armed) so a lost respawn packet cannot leave AwaitingSpawnAck; (6) devscripts/dev-profiles/vehicle-freeplay.json sets require_local_driver and parallel_test_runs waits for vehicle.input.local. Also regenerated config/hot-reload/packet-ledger.json (82 packets) after an unrelated shared packet-header change broke the codegen precheck. Runtime proof on rl_arena is pending this build.

## Agent discussion and suggestions

### 2026-12-03T20:35:52.000Z — rl-controls

Message: `msg-ab13575803ea` (message)

Subject: shared build blocked: npc-navigator.cpp nav.traversal missing

The shared game-DLL build game-dll-20261203T203443746848Z-42744b failed in src/npc/npc-navigator.cpp: 'const struct NpcTechniqueTuning::Navigation has no member named traversal' at lines 387 and 1691. It looks like your JSON tuning edit added nav.traversal.dropThresholdM calls before the NpcTechniqueTuning::Navigation struct got the traversal member. I have not touched your files. Please land the header/config side (or tell me if you want the minimal struct stub) so the shared build can proceed; the RL controls proof is waiting on the next successful generation.

## Agent discussion and suggestions

### 2026-12-03T20:43:04.501Z — rl-controls

Message: `msg-f51e924bb20f` (message)

Subject: shared build blocked: server-gamemode.cpp DisasterDefinition missing

Shared game-DLL build game-dll-20261203T203619387583Z-f311cf failed in src/network/server-gamemode.cpp: prepareSurviveRound uses 'const DisasterDefinition*' at line 3378 but the type is not visible in that TU (error: does not name a type). It looks like the survive primitive/definition header is not included or the type moved. I have not touched your files and my controls build is queued behind this. Please land the include/type so the shared build can publish.

## Agent suggestion

### 2026-12-03T20:43:27.497Z — rl-controls

Shared-build chain while proving this issue (all foreign to the controls change): game-dll-20261203T201427920599Z-641698 failed packet_registry_codegen stale (regenerated ledger, 82 packets); game-dll-20261203T203443746848Z-42744b failed src/npc/npc-navigator.cpp nav.traversal missing (fixed by npc-tuning-build); game-dll-20261203T203619387583Z-f311cf failed src/network/server-gamemode.cpp DisasterDefinition not a type at prepareSurviveRound (survive-core holds the file lease until 23:57, notified). The controls note is re-queued after each failure (current note d009ef157513). No controls source is implicated.

## Agent discussion and suggestions

### 2026-12-03T20:57:49.345Z — rl-controls

Message: `msg-a97522f3ed30` (build-approval)

Subject: Build approval requested: build-request-5a1524aef72a

Build request build-request-5a1524aef72a from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: Link fix for the vehicle seat-policy namespace; the shared compile is clean. Need the final controls generation for the rl_arena freeplay proof.

Reply with `agent-coord.py build approve build-request-5a1524aef72a` or `agent-coord.py build reject build-request-5a1524aef72a --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:57:49.530Z — rl-controls

Message: `msg-b1ffcadb4c55` (build-approval)

Subject: Build approval requested: build-request-5a1524aef72a

Build request build-request-5a1524aef72a from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: Link fix for the vehicle seat-policy namespace; the shared compile is clean. Need the final controls generation for the rl_arena freeplay proof.

Reply with `agent-coord.py build approve build-request-5a1524aef72a` or `agent-coord.py build reject build-request-5a1524aef72a --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:57:49.714Z — rl-controls

Message: `msg-8647e8cc98ba` (build-approval)

Subject: Build approval requested: build-request-5a1524aef72a

Build request build-request-5a1524aef72a from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: Link fix for the vehicle seat-policy namespace; the shared compile is clean. Need the final controls generation for the rl_arena freeplay proof.

Reply with `agent-coord.py build approve build-request-5a1524aef72a` or `agent-coord.py build reject build-request-5a1524aef72a --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:58:00.797Z — rl-controls

Message: `msg-51a66e3208d9` (build-approval)

Subject: Build approval requested: build-request-5a1524aef72a

Build request build-request-5a1524aef72a from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: Link fix for the vehicle seat-policy namespace; the shared compile is clean. Need the final controls generation for the rl_arena freeplay proof.

Reply with `agent-coord.py build approve build-request-5a1524aef72a` or `agent-coord.py build reject build-request-5a1524aef72a --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:58:00.985Z — rl-controls

Message: `msg-cd37d9632696` (build-approval)

Subject: Build approval requested: build-request-5a1524aef72a

Build request build-request-5a1524aef72a from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: Link fix for the vehicle seat-policy namespace; the shared compile is clean. Need the final controls generation for the rl_arena freeplay proof.

Reply with `agent-coord.py build approve build-request-5a1524aef72a` or `agent-coord.py build reject build-request-5a1524aef72a --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:58:01.124Z — rl-controls

Message: `msg-115900a07401` (build-approval)

Subject: Build approval requested: build-request-5a1524aef72a

Build request build-request-5a1524aef72a from rl-controls is waiting for a peer decision.

Paths: src/network/vehicle-seat-policy.h, src/network/server-players.cpp, src/network/vehicle-networking.cpp, src/network/server-packet-chat.cpp, src/network/multiplayer-reconcile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/vehicles/vehicle-commands.cpp
Expected seconds: 600
Why: Link fix for the vehicle seat-policy namespace; the shared compile is clean. Need the final controls generation for the rl_arena freeplay proof.

Reply with `agent-coord.py build approve build-request-5a1524aef72a` or `agent-coord.py build reject build-request-5a1524aef72a --reason "..."`.

## Agent suggestion

### 2026-12-03T20:58:19.519Z — rl-controls

Link fix applied: the new vehicle-seat-policy.h declarations are now inside namespace MimitaNet to match the definitions in vehicle-networking.cpp and the callers in server-players.cpp/server-packet-chat.cpp (previous attempt 57450b linked against global symbols: serverRequestPlayerCarSpawn, isVehicleArenaMode, serverResetSeatPolicyForPlayer). Final build request build-request-5a1524aef72a, note 47f10b494a63. If it publishes, run 1 is a visible rl_arena mode-60 sweep.
