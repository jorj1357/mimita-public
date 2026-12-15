# Normal dashboard launch RocketGPU regression and retained-server hot-swap restore

# Task

- Task ID: work-8415ed4f2106
- Owner: Atlas
- Summary: extended the normal dashboard launch regression to prove RocketGPU default selection, published generation delivery, accepted identity hashes, no silent fallback, and all three Gate 2 gameplay fixes; fixed retained-server hot-swap vehicle/ball rehydration uncovered by that proof; verified the normal `build-or-launch` path on generation 1268.
- Status: Complete for the normal dev-loop RocketGPU launch proof on generation 1268.
- Date, time, timezone: 2026-12-15T01:28:00+00:00
- Branch: codex/creative-studio
- Session ID: session-feebc92e3b7f

# Requested behavior

Make RocketGPU the default authoritative physics backend for Rocket League mode in
the normal human dev-loop launch (`dashboard build-or-launch`, mode 60,
`rl_arena`) with `MIMITA_RL_PHYSICS_BACKEND` unset. Preserve explicit `mimita`
and `rocketsim` debugging overrides, fail visibly if RocketGPU initialization
fails without silent fallback, and add a regression that launches through the
same normal dashboard path. Preserve the accepted RocketGPU solver/arena
baseline and Gate 2 fixes (client mirror, converted controls, infinite boost)
without changing native physics constants.

# Decision record

- Problem and observed evidence:
  1. Human normal launch run `20261215_005000` loaded published generation 1263
     but both client and retained server logged `vehicle.physics.backend.selected
     backend=mimita` with `MIMITA_RL_PHYSICS_BACKEND` unset; agent test runs had
     set the environment override explicitly.
  2. After Newton's default-selection build (generation 1266), normal launch run
     `20261215_011108` logged client `backend=rocketgpu`,
     `selection_source=default`, `explicit_override=false` with the full accepted
     identity and a passing regression probe, but had no server selection,
     no `vehicle.prediction.disabled`, no `vehicle.server.spawned`, and no
     `arena.ball.state`. The retained server PID 20224 started at
     `2026-12-14T19:23:41Z` on gen 1, first hot-swapped at
     `2026-12-14T19:37:54Z` to gen 1243, and had zero `vehicle.*` events from
     that swap onward. A generation swap reloads the DLL, resetting the
     DLL-local `VehicleSystem` `mServerProcess=false` and creating an empty
     `PhysicalEntitySystem`; `serverTickVehicles` returned at line 1423 before
     loading vehicle config, registering the fixed-tick callback, spawning
     authored vehicles, restoring the arena ball, or selecting the server
     backend. The previous `sSpawnedVehicleHash` stamp fixed only the spawn
     branch and could never be reached behind the false `mServerProcess` gate.
  3. The existing dashboard launch check validated launch stages, manifest,
     daemon RPC, PIDs, snapshots, and window visibility, but did not require the
     published generation, default RocketGPU identity, no-fallback events, or
     Gate 2 gameplay fixes on the normal launch path.
- Options considered:
  1. Require `MIMITA_RL_PHYSICS_BACKEND=rocketgpu` or special launch flags for
     normal launches - rejected because the human dashboard launch must not
     depend on environment overrides or agent-only test sessions.
  2. Fall back silently to MiMITA/RocketSim when RocketGPU fails or when a
     retained server swaps - rejected because initialization/ownership failures
     must be visible and fail closed.
  3. Keep client-side prediction or tune native solver/ball/boost constants -
     rejected because it creates two authorities and violates the accepted
     baseline.
  4. Add normal-launch RocketGPU assertions to the existing dashboard regression
     and restore server vehicle/ball runtime once per new generation in
     `serverTickVehicles` - chosen because it fixes the actual delivery path and
     retained-server hot-swap gap without changing native physics or the
     existing fresh-server startup behavior.
- Why this option: the normal dashboard launch is the user path that failed; the
  check now fails closed on old generation, env override, MiMITA selection,
  identity mismatch, failure events, missing mirror/ball ownership, or probe
  failures. Restoring `setServerProcess(true)`, `loadConfig`, `registerFixedTick`,
  and authored arena ball respawn on a generation swap makes the retained server
  behave like a fresh server while preserving the accepted solver/arena/config.
- Falsifiable check: `python devscripts/check-dashboard-launch.py` on the normal
  `build-or-launch` path with `MIMITA_RL_PHYSICS_BACKEND` unset exits 0 with
  published=client=server generation, both journals selecting `rocketgpu` with
  `selection_source=default`, `explicit_override=false`, accepted hashes,
  `vehicle.prediction.disabled`, ball `serverDriven=true`, zero
  `arena.ball.soft_correct`/pose errors/backend failure events, and probe
  `ok/mapping_ok/input_directions_ok/infinite_boost_ok=true`.
- Rollback: revert `devscripts/check-dashboard-launch.py`,
  `devscripts/quality/test_check_dashboard_launch.py`, and the
  `serverTickVehicles` restore/ball-spawn additions in
  `src/network/vehicle-networking.cpp`; no native solver, arena, or vehicle
  physics constant changed.

# Exact implementation changes

## Normal-launch RocketGPU regression

- `devscripts/check-dashboard-launch.py`: for Rocket League launches, refuses to
  run if the caller set `MIMITA_RL_PHYSICS_BACKEND`; reads published generation
  and DLL from `build/game/current.json`; verifies client loaded DLL generation
  and server `game.hotness.summary` generation match published; requires the
  latest client/server `vehicle.physics.backend.selected` to be `rocketgpu`,
  `selection_source=default`, `explicit_override=false`, with client/server
  identity fields matching each other and
  `config/reference/rocketgpu-accepted-baseline.json`; forbids
  `vehicle.physics.backend.failed`/`init_failed`/`ownership_conflict`; requires
  client `client_role=authoritative_snapshot_mirror`, `local_solver=false`,
  `vehicle.prediction.disabled`, `arena.ball.state` `serverDriven=true`, zero
  `arena.ball.soft_correct` and zero `vehicle.pose.server_error`/
  `server_divergence`; runs `rl_regression_probe` through the root dev-loop on
  the normally launched client and requires all probe true fields.
- `devscripts/quality/test_check_dashboard_launch.py`: added launch-evidence
  unit tests for RocketGPU normal-launch acceptance and every failure condition
  above (old generation, env override source, MiMITA backend, identity/hash
  mismatch, client mirror role, prediction-disabled/ball ownership/probe/soft
  corrections/init failure).

## Retained-server hot-swap runtime restore

- `src/network/vehicle-networking.cpp`: in `serverTickVehicles`, when a new
  generation's `VehicleSystem::isServerProcess()` is false, restore the
  authoritative server role with `setServerProcess(true)`, call
  `loadConfig("config/vehicles")` and `registerFixedTick()`, and emit
  `vehicle.server.runtime_restored` with
  `reason=generation_swap_reset_server_process`, `config_loaded`, and
  `fallback=false`. In the map-spawn branch, when the authored map has an arena
  ball but the new generation's `PhysicalEntitySystem` has none, respawn it via
  `ArenaBall::spawnFromMap` and log `arena.ball.spawn-failed` only on failure.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/check-dashboard-launch.py` | dashboard launch identity/visibility check only | validates RocketGPU default launch, generation delivery, identity/baseline, no-fallback, ball mirror, and probe | regression coverage for human path | revert |
| `devscripts/quality/test_check_dashboard_launch.py` | launch evidence tests | adds RocketGPU normal-launch failure/acceptance tests (33 tests total with regression suite) | keep the launch contract honest | revert |
| `src/network/vehicle-networking.cpp` | returned early when new DLL `mServerProcess=false` after swap; no arena ball restore | restores server vehicle runtime once per generation and respawns authored arena ball on a fresh DLL entity system | fix retained-server launch | revert |

Newton's default-selection/canonical source edits in
`src/vehicles/rl-physics-owner.h`, `src/vehicles/rocketsim-backend.cpp`,
`src/vehicles/vehicle-system.cpp`, and
`src/network/multiplayer-physical-entities.cpp` (generation 1266), plus his
spec/issue updates, remain owned by Newton.

# Validation

- Source/build: Atlas build request `build-request-fe1a295098f0` (note
  `87dcac21d21f`) published generation 1268, attempt
  `game-dll-20261215T012221696772Z-f54146`, DLL
  `build\game\generation-1268\game-g1268.dll`, revision
  `2665ab8cef9c88b168d02eae38a0dcedf367e466ca6554d62afa3cb01c28046d`,
  code hash `8a89d526822456da846a1df377a2a2ab6d1494f16aeebeb7f5277c341c215409`;
  no compile/link errors. Postmortem
  `.dev/build-timings/game-dll-20261215T012221696772Z-f54146.json`: 41.186s
  total vs 90s budget, 2 compiled / 746 skipped, slowest TU
  `src/network/vehicle-networking.cpp` 22.5s; mean host CPU 79.42% (peak
  96.92%), min available memory 1102.4 MB; suggestion: keep concurrent builds
  and tests off the critical path. Build evidence is separate from runtime
  evidence.
- Runtime proof: normal dashboard `build-or-launch` run `20261215_012430`
  (launch ID `2026-12-15T01:24:30.635Z`, request
  `dashboard-check-1d0bcbb666`, result succeeded / stage complete / succeeded,
  no backend env override; requested through
  `devscripts/check-dashboard-launch.py`). Retained server PID 20224 hot-swapped
  to generation 1268 at `2026-12-15T01:23:03Z` and logged
  `vehicle.server.runtime_restored` (`config_loaded=true`), two
  `vehicle.server.spawned` (`octane_rl`), `arena.ball.spawned`, and latest
  `vehicle.physics.backend.selected` `backend=rocketgpu`,
  `selection_source=default`, `explicit_override=false`, full accepted identity
  (`engine_version=1.4.1`, `reference_revision=506bb8ab...`,
  `library_sha256=d924d66f...`, `geometry_hash=arena_manifest_sha256=5741b495...`,
  `collision_triangle_count=8020`, `tick_rate_hz=120`). Client PID 10340 loaded
  published `game-g1268.dll`, logged the matching accepted identity with
  `client_role=authoritative_snapshot_mirror`, `local_solver=false`,
  `selection_source=default`, `explicit_override=false`,
  `vehicle.prediction.disabled=1`, `arena.ball.state serverDriven=true`,
  `vehicle.physics.backend.regression_probe` all of
  `ok/mapping_ok/input_directions_ok/infinite_boost_ok=true`, and zero
  `arena.ball.soft_correct`, zero `vehicle.pose.server_error`/`server_divergence`,
  and zero backend failure/init/ownership events.
- Regression check result: `python devscripts/check-dashboard-launch.py
  --check-only --json` exit 0, `passed=true`, 0 failures, published=client=server
  generation 1268, snapshots=38, client window visible, saved
  `.dev/launch_check_012430.json`.
- Unit contract: `python -m unittest devscripts.quality.test_check_dashboard_launch
  devscripts.quality.test_rocketgpu_regressions -v` -> 33 tests passed.

# Human acceptance

- Normal launch path was exercised through the real dashboard control action,
  not an isolated agent run. Automated runtime evidence proves the client and
  server journals on generation 1268; human visual/feel acceptance of the
  retained-server hot-swap launch is not claimed in this changelog.
