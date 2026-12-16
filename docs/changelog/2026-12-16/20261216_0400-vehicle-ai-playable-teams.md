# Vehicle AI Task 1 playable delivery and Task 2 configurable teams

## Task

- Task ID: vehicle-ai-playable-teams
- Session ID: vehicle-ai-impl (session-139a1f9834d1 / work-12fa3a49a796)
- Owner: vehicle-ai-impl
- Focus: issue-e861af9f7a13 Task 1 live playable Whiskers opponent and Task 2 configurable blue/orange bot rosters and team changes
- Status: Task 1 and Task 2 verified live on game generation 1315; Task 3 Lua Vehicle Match not implemented in this session
- Date, time, timezone: 2026-12-16T04:00:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: 2ee192f21
- Final commit: current session commits (adapter/scenarios/capability files); shared Luau/capability-registry edits remain uncommitted with concurrent agents' changes

## Pre-existing changes

The shared working tree carried concurrent creative-platform/C03/C05/replay/camera changes, including `src/luau/luau-script-host.cpp`, `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md`, `src/engine/whole-game-entry.cpp` and `devscripts/dev_loop/parallel_test_runs.py`. Those were preserved and not reverted; the build for generation 1315 included the pending command-reader readiness fix from the other agent.

## Requested behavior

Deliver exact copy-pasteable commands to enter Vehicle Freeplay and play against a Whiskers opponent immediately; implement and verify `vehicle_bots blue|orange <n> [model]`, `vehicle_bots clear`, and `vehicle_team blue|orange|spectator`, with engine-valid mixed human/bot populations and model-specific Whiskers team-size enforcement; verify 1v0, 1v1, 2v2 and 3v3.

## Decision record

- Problem and observed evidence: only a single legacy auto-claiming bot existed; no roster or team commands, no bot configuration visibility to Luau, and the test-run runner temporarily expected a command-reader-opened event that was only in the uncommitted `whole-game-entry.cpp`.
- Options considered:
  1. Native bot scheduler in C++ — rejected: scheduling/model orchestration belongs in Luau; native layer should own validation, capabilities and authoritative control.
  2. One C++ bot per command with duplicated inference logic — rejected: duplicates the verified async model service and adapter.
  3. Chosen: server-authoritative command validation/config in the capability layer, one read-only `vehicle.bot_config()` Luau capability, and a multi-bot scheduler in the generated Luau adapter; legacy no-command behavior remains one auto bot.
- Why this option: preserves a single inference/model/encoder path, validates model team limits separately from engine team capacity, supports dynamic spawn/despawn for extra slots, and kept the existing single-bot scenario passing.
- Falsifiable check: `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_ai_teams_v1.json` returns verdict PASS 26/26 on gen 1315, and `vehicle_ai_whiskers_v1.json` still returns PASS 9/9; rejects 4+ per team while accepting 1-3 and emitting controller claims only for owners 1001-1003/2001-2003 (plus legacy 1001 before clear).
- Rollback: revert the Task 2 command/capability/adapter/scenario changes; no existing single-bot or other agent changes were removed.

## Specification alignment

- Updated `docs/specs/gamemodes/vehicle-ai.md` decision log with the Task 2 command contract, model-vs-engine validation, `vehicle.bot_config()` additive read-only capability and live evidence.
- `vehicle_bots`/`vehicle_team` match the requested command names and server-authoritative contract; model-specific limit is read from `config/models/whiskers_v5.json` (`declared_team_sizes` [1,2,3]); engine capacity comes from `config/gamemodes/vehicle_freeplay.json` team capacity. Task 3 Lua Vehicle Match (intermission/countdown/timer/overtime/rounds/HUD) remains open.

## Exact implementation changes

- `src/vehicles/vehicle-script-capabilities.h/.cpp`: added `botConfig()` and `applyVehicleBotsCommand()`/`setPlayerTeam()`; model manifest validation, engine capacity lookup, roster change/rejection events, persistent per-team counts/models, `vehicle.match.roster_changed` results.
- `src/luau/luau-script-host.cpp`: `vehicle.bot_config` binding and terminal commands `vehicle_bots`/`vehicle_team` (forward to server when connected; local fallback).
- `src/network/server-packet-chat.cpp`: server chat handlers for `vehicle_bots` (admin/host) and `vehicle_team` (caller, sets `matchTeam`/community team).
- `config/luau/capabilities.json`, generated `docs/specs/mods/luau-api-reference.md`, `config/luau/mimita-api.luau`: registered `vehicle.bot_config`.
- `devscripts/experiments/vehicle_ai/generate_luau_adapter.py` and generated `scripts/modes/whiskers_adapter.luau`: multi-bot reconciliation (claim preferred unoccupied authored car, spawn `octane_rl` at separated kickoff rows when none free, release/despawn removed bots, per-bot session/async job/controls); legacy `config.auto` single-bot path retained.
- `devscripts/scenarios/vehicle_ai_teams_v1.json`: live command/roster scenario (1v0, 1v1, 2v2, 3v3, clear, 0 counts, 4/9 rejection, team blue/orange/spectator).
- Builds: generation 1314 compiled initial Task 2 code; retry exposed a helper-order compile error (`emitRosterChanged` before `emit`), fixed; preflight disk pressure freed by pruning obsolete hotswap-rollback DLLs and build caches; generation 1315 published via `build-request-0a08c12fd963` (attempt `game-dll-20261216T034125296849Z-81ef36`, DLL sha256 `e27fb52d9e5d974f83d8b88ba1911257f64dd8997bd78ef04ae4982bb577764c`).

## Verification evidence

- `vehicle_ai_teams_v1` live run `20261216_035651` on generation 1315: PASS 26/26 assertions; result `logs/2026-12-16/20261216_035651/scenario-results/vehicle_ai_teams_v1-scenario-vehicle_ai_teams_v1-e2d4fb93.json`; server journal has 7 `vehicle.controller.claim` (legacy + owners 1001,2001,1002,2002,1003,2003), no owner 1004/2004, roster OK events for bots 1/2/3 both teams and blue/orange spectator team changes, rejected 4 and 9, 1251 ready inference events and 737 applied inputs, no crash.
- `vehicle_ai_whiskers_v1` regression live run `20261216_035757` on generation 1315: PASS 9/9 assertions; result `logs/2026-12-16/20261216_035757/scenario-results/vehicle_ai_whiskers_v1-scenario-vehicle_ai_whiskers_v1-70be2e70.json`; 1 claim owner 1001, 200 ready inferences, 189 applied inputs.
- Playable immediate run `20261216_035851` generation 1315 online (legacy bot claimed vehicle 2 owner 1001, model loaded hashes_ok true, applied inputs) left visible for the user; earlier playable run `20261216_024822` gen 1312 also online.
- `python devscripts/luau-api-docs.py --check` ok (156 entries); `python devscripts/quality/test_capability_registry.py` OK (11 tests); `python devscripts/packet_registry_codegen.py --check` ok packets=89.

## Residual work

- Task 3 Lua Vehicle Match is not implemented: no 10s intermission/timer/countdown/overtime/rounds/scoreboard HUD state machine yet.
- No new independent module target was added for the roster command parsing/validation; it is verified live through the scenario.
- Task 2 engine-valid populations beyond Whiskers limit were not exercised (Whiskers intentionally rejects >3); mixed human/bot rosters are supported by keeping human-owned cars out of bot claims and assigning bots to requested teams.
