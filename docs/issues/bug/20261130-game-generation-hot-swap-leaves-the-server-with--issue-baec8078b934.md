# issue-baec8078b934: Game-generation hot swap leaves the server with no authored vehicles

## Human report (verbatim, immutable)

> Run 20261130_060048: the server logged game.generation.swap_begin -> old_shutdown -> new_init -> activated in the first second, then arena.config.loaded and gamemode.match.configured vehicle_freeplay with 2 authored spawns, but zero vehicle.server.spawned, zero vehicle.state and zero arena.ball.state across 2105 events; the client connected and reported va_wall_drive success with no seated vehicle.


## Agent suggestion

### 2026-12-15T01:23:26.345Z — Newton

Observed on 2026-12-15: retained server PID 20224 started gen 1242 at 19:23:42 with server.policy.startup/arena.ball.spawned/2 vehicle.server.spawned, then after hot-swaps through gen 1266/1267 (game.generation.new_init at 01:09:47.381Z and 01:12:59.436Z) its journal had zero vehicle.* events, zero arena.ball.spawned, zero vehicle.physics.backend.selected after startup, and client normal launch 20261215_011108 (gen1266) had no vehicle.entered/prediction.disabled/arena.ball.state. Root cause: each new generation resets DLL-local VehicleSystem::mServerProcess=false and PhysicalEntitySystem/arena ball, so serverTickVehicles returns at line 1423 before loadConfig/registerFixedTick/authored vehicle spawn/arena ball restore/backend selection. Cross-link issue-30da01e20757. Atlas patch in src/network/vehicle-networking.cpp restores server role/config/fixed tick on the new generation and respawns arena ball via ArenaBall::spawnFromMap; awaiting build/runtime verification.

## Agent suggestion

### 2026-12-15T01:26:25.709Z — Atlas

Recurrence/follow-up evidence 2026-12-15: the prior DLL-local spawn stamp fix (sSpawnedVehicleHash) did not restore VehicleSystem::mServerProcess or register the fixed-tick callback after a generation swap. Root retained server PID 20224 had zero vehicle.* events from its first swap 2026-12-14T19:37:54Z (gen1243) through gen1267; on gen1268 the new serverTickVehicles check showed vehicle.server.runtime_restored reason=generation_swap_reset_server_process, then spawned 2 authored octane_rl cars and arena.ball.spawned at 2026-12-15T01:23:03Z. Current fix in src/network/vehicle-networking.cpp also re-spawns the authored arena ball through ArenaBall::spawnFromMap after a generation swap (new DLL PhysicalEntitySystem is empty). Proof: normal dashboard launch run 20261215_012430 gen1268 has server vehicle.server.spawned=2, arena.ball.spawned=1, backend rocketgpu/default, client vehicle.prediction.disabled=1, arena.ball.state serverDriven=true, probe ok=true, check-dashboard-launch --check-only pass; build build-request-fe1a295098f0 generation 1268.
