# Normal gameplay vehicle AI auto-init and command verification

## Task

- Task ID: vehicle-ai-normal-play-autoload
- Session ID: vehicle-ai-fix (work session 2026-12-16T04:58:36Z)
- Owner: vehicle-ai-fix
- Focus: issue-e861af9f7a13 — `vehicle_bots orange 1` updates the roster in ordinary gameplay but no visible/functional bot spawns
- Status: Fixed and verified live on game generation 1332; visible isolated session `20261216_073027` left online
- Date, time, timezone: 2026-12-16T07:35:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: ae7f3c390
- Final commit: this changelog, `devscripts/scenarios/vehicle_ai_normal_play_v1.json`, and `docs/handoffs/2026-12-16-vehicle-ai-milestones-handoff.md`; compiler inputs remain uncommitted because shared files contain concurrent agents' edits

## Pre-existing changes

The shared tree carried concurrent creative-platform/C07/C08/C09, replay-world, vehicle-match and dev-loop changes in `src/luau/luau-script-host.cpp`, `src/ai/model-service.cpp`, `src/vehicles/vehicle-script-capabilities.cpp`, `src/creative/*`, `src/network/*`, `scripts/modes/vehicle_match/init.luau`, configs and docs. All were preserved. Unrelated build failures in `src/creative/creative-video.cpp`, `src/replay/replay-world.cpp` and the gen-1330 EXE/DLL `ServerVehicleState` ABI mismatch were repaired by their owners before generation 1331/1332 published.

## Requested behavior

From issue-e861af9f7a13 user context `ctx-a28ebfe6b502` (2026-12-16T04:57:20Z):

> BUG: Vehicle bots do not spawn when I attempt to spawn them during normal gameplay.
> 1. Launch MiMITA normally.
> 2. Select the vehicle game mode through the ordinary menu.
> 3. Enter the arena.
> 4. Open the in-game terminal.
> 5. Execute `vehicle_bots orange 1`.
> 6. Observe whether a visible, functional bot actually spawns.
>
> Do not consider roster-change events alone sufficient proof that bots spawned.
> Add a regression scenario that reproduces the ordinary user-facing gameplay path without manually injecting `luau_vehicle_demo` or `luau_project vehicle-ai-whiskers`.
> Verify these commands in the running game: `vehicle_bots orange 1`, `vehicle_bots orange 2`, `vehicle_bots orange 3`, `vehicle_bots orange 0`, `vehicle_bots clear`, `vehicle_team orange`, `vehicle_team blue`.
> For every command, verify the exact number of actual spawned vehicles, controller ownership, team assignment, client replication and visible gameplay.
> If a command fails, display an explicit reason in the in-game terminal.

## Root cause

The user's ordinary live session journal `logs/2026-12-16/20261216_045412/client-01/events.jsonl` (generation 1321) showed the command reached and was accepted by the authoritative server (`network.server-command.result-sent accepted=true status=applied: vehicle_bots orange 1 whiskers_v5`, `vehicle.match.roster_changed`), but the ordinary GUI-hosted server never created or pinned the `vehicle-ai-whiskers` Luau project. With no Luau adapter loaded, there was no `luau.script.loaded`, no `vehicle.ai.model_loaded`, no `vehicle.controller.claim`, no `vehicle.spawned`, no inference and no inputs. The automated scenarios had always injected `luau_vehicle_demo` and `luau_project vehicle-ai-whiskers`, hiding the missing ordinary-path initialization.

## Decision record

- Problem and observed evidence: normal `vehicle_freeplay` launch never auto-created/pinned the vehicle AI project, so `vehicle_bots` changed only server roster state; earlier automated scenarios masked this by explicitly running `luau_vehicle_demo`/`luau_project`. A second issue found during verification: spawning a bot car with `driver_actor_id = ownerId` made the human-seat cleanup emit a spurious `vehicle.controller.released {owner_kind: human, reason: player_disconnected_or_missing}` for the bot owner before its claim landed.
- Options considered:
  1. Require a startup terminal command or menu click to create the project — rejected: the user must not run any development command in normal gameplay.
  2. Load the script directly in C++ without the WorldProject store — rejected: duplicates project ownership and bypasses the existing editor/runtime project surface.
  3. Chosen: in `ensureVehicleModeProjectAuto` called from the server tick, after the server world has initialized (tick >= 60), automatically create/write/pin the mode's Luau project (`vehicle-ai-whiskers` for freeplay/arena, `vehicle-match` for vehicle_match) and emit `vehicle.ai.project_auto_loaded` (or `vehicle.ai.project_auto_failed` with 300-tick retries). Make model path resolution robust to cwd/repo-root (env, cwd, ancestor search) and validate adapter script/ONNX runtime/model file availability before accepting `vehicle_bots`, rejecting with explicit terminal-visible reasons. Stop putting bot placeholder ids into human seat occupants on script-spawned bot cars so seat cleanup cannot clear/log fake human disconnects before claim.
- Why this option: normal launch now uses the same WorldProject store and Luau adapter as manual initialization with no user command; explicit validation prevents silent roster-only acceptance; delayed initialization avoids spawning a legacy bot before authored map vehicles exist.
- Falsifiable check: `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_ai_normal_play_v1.json` returns PASS 29/29 on generation 1332 with no `luau_vehicle_demo`/`luau_project` steps, including absence of `process.crash` and any fake human `player_disconnected_or_missing` release.
- Rollback: remove `ensureVehicleModeProjectAuto` auto-call and the validation/adapter changes; the rest of the tree is unaffected.

## Specification alignment

- Follows `docs/specs/gamemodes/vehicle-ai.md` normal-mode requirements in issue-e861af9f7a13: AI initializes automatically, no manual project commands are required, Whiskers V5 accepts 1-3 per side and rejects 4 with an explicit explanation, and `vehicle_bots`/`vehicle_team` remain server-authoritative.
- No new event type was introduced: `vehicle.ai.project_auto_loaded`/`vehicle.ai.project_auto_failed` are additive diagnostics emitted by the existing project-load owner.

## Exact implementation changes

- `src/luau/luau-script-host.cpp`: added `ensureVehicleModeProjectAuto(tick)` invoked from `serverTick` (tick >= 60, mode gated to `vehicle_freeplay`/`vehicle_arena`/`vehicle_match`, preserves explicit different project override, 300-tick failure retry), emits `vehicle.ai.project_auto_loaded`/`vehicle.ai.project_auto_failed`; `createVehicleAiProject()` returns bool, locates `scripts/modes/whiskers_adapter.luau` via cwd ancestor search, and writes/pins the project.
- `src/ai/model-service.cpp`: `repoPath()` now resolves relative model/onnx files from env, cwd, and up to 8 cwd ancestors for ordinary executable working directories.
- `src/vehicles/vehicle-script-capabilities.cpp`: `applyVehicleBotsCommand()` validates adapter script, ONNX Runtime DLL and resolved model file before mutating roster, rejecting with explicit `rejected: ...` text; unknown model, unsupported size (e.g. `rejected: model whiskers_v5 supports team sizes up to 3 (got 4)`), script/runtime/model missing reasons are terminal-visible through the existing `ack` path (`[SERVER]`/`[SERVER REJECT]` in `multiplayer-tick.cpp`).
- `scripts/modes/whiskers_adapter.luau` and `devscripts/experiments/vehicle_ai/generate_luau_adapter.py`: removed the placeholder `driver_actor_id = ownerId` argument from script bot `vehicle.spawn`; team is set through `team.set` and spawn position, preserving authored-car claim preference and avoiding fake human-seat cleanup events.
- `devscripts/scenarios/vehicle_ai_normal_play_v1.json`: new ordinary-path regression scenario (launch mode 60, profile vehicle-freeplay, map rl_arena, no manual project injection; waits for auto project/script/model; runs all seven commands plus rejected `orange 4`; asserts actual claims 2001-2003, max 4 bot claims, no 2004, orange team roster events on vehicle 3/4, at least 2 orange `vehicle.spawned`, 2 `vehicle.despawned`, client mirror spawns, valid client wheel textures for vehicles 3/4, 12+ ready inference, 6+ applied inputs, movement speed >= 0.3 m/s for each owner, releases, clear/team events, explicit rejection and no crash; also asserts absence of fake human `player_disconnected_or_missing` releases).

## Build evidence

- Generation 1331 published via request `build-request-7e42b9ddc49a` (attempt `game-dll-20261216T062533634335Z-839812`, 1642.6s, 72 compiled, DLL `build/game/generation-1331/game-g1331.dll`, sha256 `1f651eb27e4c5577bbca357e002b230f0d262c2e85232537b67af9ef5a7abd1c`) — included auto-init but not the tick-60 delay.
- Generation 1332 published via request `build-request-43716ef71865` (attempt `game-dll-20261216T065438694588Z-3b67e9`, 492.9s, 8 compiled, DLL `build/game/generation-1332/game-g1332.dll`, sha256 `a3df3c7f2a3de7f0ae2336d1b39de55734ab5f6240cd2ca6fa083db70d4eb344`) — includes tick-60 delayed auto-init and all three edited C++ files; snapshot verified at `src/luau/luau-script-host.cpp:9708`.
- `python devscripts/packet_registry_codegen.py --check` -> `[PACKET CODEGEN] ok packets=89`.
- Build evidence is separate from runtime proof below.

## Verification evidence

- Regression scenarios on generation 1332:
  - `vehicle_ai_normal_play_v1` run `20261216_072754`: PASS 29/29; result `logs/2026-12-16/20261216_072754/scenario-results/vehicle_ai_normal_play_v1-scenario-vehicle_ai_normal_play_v1-1bf0eef7.json`.
  - preserved `vehicle_ai_teams_v1` run `20261216_072856`: PASS 26/26; result `logs/2026-12-16/20261216_072856/scenario-results/vehicle_ai_teams_v1-scenario-vehicle_ai_teams_v1-41bb962b.json`.
  - preserved `vehicle_ai_whiskers_v1` run `20261216_072945`: PASS 9/9; result `logs/2026-12-16/20261216_072945/scenario-results/vehicle_ai_whiskers_v1-scenario-vehicle_ai_whiskers_v1-8b15a1ff.json`.
  - An earlier run `20261216_070526` of `vehicle_ai_whiskers_v1` was BLOCKED by a transient test-client connection failure; rerun on the same generation passed, and another rerun after the adapter fix (`20261216_072945`) also passed.
- Visible ordinary-path session (pinned generation 1332): `python devscripts/dev-loop.py --start-test-run --test-profile vehicle-freeplay --test-launch-mode 60 --test-map rl_arena --test-game-generation 1332 --visible` -> run `20261216_073027` online, left running clean (no bots) for the user; server journal `logs/2026-12-16/20261216_073027/server-01/events.jsonl`, client journal `logs/2026-12-16/20261216_073027/client-01/events.jsonl`.
- Auto-init evidence in run `20261216_073027`: `vehicle.ai.project_auto_loaded {project_id: vehicle-ai-whiskers}` (line 150), `luau.script.loaded {script_id: whiskers-adapter, source_hash: 7785a26f...}` (line 151) without `luau_vehicle_demo`/`luau_project`, `vehicle.ai.model_loaded {model_id: whiskers_v5, hashes_ok: true}` (line 156); baseline authored `vehicle.server.spawned` vehicles 1 and 2; legacy bot claim owner 1001 on vehicle 2 (line 157).
- Each command delivered through the client terminal (`terminal.command.received`/`terminal.command.completed`) and acknowledged in client journal `network.server-command.result`:
  - `vehicle_bots orange 1` -> applied; released legacy 1001 vehicle 2, claimed vehicle 2 by bot 2001, `vehicle.match.roster_changed team=orange actor_or_bot=vehicle:2`; orange bot count 1; client wheel mesh/texture valid for vehicle 2; owner 2001 max speed 5.182 m/s, last distance 20.17 m; ready inference session 2 = 327.
  - `vehicle_bots orange 2` -> applied; spawned actual vehicle 3 (`team=orange, template=octane_rl`), claimed by bot 2002, roster `vehicle:3`; total 3 cars (1,2,3) with 2 orange bots; client `physical_entity.mirror_spawned network_id=1002` and valid wheel texture vehicle 3; owner 2002 max speed 11.576 m/s, distance 28.33 m; inference session 3 = 225.
  - `vehicle_bots orange 3` -> applied; spawned actual vehicle 4 (`team=orange, template=octane_rl`), claimed by bot 2003, roster `vehicle:4`; total 4 cars with 3 orange bots; client mirror network_id=1003 and valid wheel texture vehicle 4; owner 2003 max speed 11.648 m/s, distance 15.89 m; session 4 = 117 ready inferences (total 899 ready across sessions).
  - `vehicle_bots orange 0` -> applied; released owners 2001/2002/2003 from vehicles 2/3/4, despawned spawned vehicles 3 and 4, roster bots:0 orange; authored vehicles 1/2 remain.
  - `vehicle_bots clear` -> applied; roster `vehicle.match.roster_changed bots:0` for blue and orange; no bot claims remain.
  - `vehicle_team orange` -> applied; `vehicle.match.roster_changed team=orange actor_or_bot=1 result=ok`.
  - `vehicle_team blue` -> applied; `vehicle.match.roster_changed team=blue actor_or_bot=1 result=ok`.
  - `vehicle_bots orange 4` -> rejected; client terminal receipt `network.server-command.result accepted=false status="rejected: model whiskers_v5 supports team sizes up to 3 (got 4)"`; no vehicle spawn, no claim owner 2004, no crash.
- No spurious `vehicle.controller.released owner_kind=human` events in run `20261216_073027`; the adapter fix removed the prior artifact seen in run `20261216_070854`.
- Both server and client journals show zero `process.crash` events; client command terminal completion count 8.

## Residual work

- Task 3 Lua Vehicle Match full implementation and Gate 2 human play record remain owned by the concurrent vehicle-match workstream; this fix focuses on the normal-play vehicle bot chain and its regression coverage.
- Mixed compiler inputs in `src/luau/luau-script-host.cpp`, `src/ai/model-service.cpp`, `src/vehicles/vehicle-script-capabilities.cpp`, `scripts/modes/whiskers_adapter.luau` and `devscripts/experiments/vehicle_ai/generate_luau_adapter.py` still carry concurrent agents' uncommitted changes and were intentionally not committed here.
