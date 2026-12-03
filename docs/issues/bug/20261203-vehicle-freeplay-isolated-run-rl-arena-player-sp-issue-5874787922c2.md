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
