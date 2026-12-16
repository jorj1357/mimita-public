# Vehicle AI milestones 1-4: observation encoder, native inference, pipeline, capabilities and Luau adapter

## Task

- Task ID: vehicle-ai-milestones
- Session ID: opencode vehicle-ai-impl (work-12fa3a49a796)
- Owner: vehicle-ai-impl
- Focus: issue-e861af9f7a13 implementation of Whiskers V5 observation encoding, native ONNX Runtime inference, decision pipeline, native Luau capability layer/bindings, and playable bot scaffolding per docs/specs/gamemodes/vehicle-ai.md
- Status: independent modules verified; integration build published (generation 1312); live one-bot Vehicle Freeplay scenario PASS (run 20261216_023534); multi-bot/teams/Vehicle Match/Gate 2 not implemented
- Date, time, timezone: 2026-12-16T02:10:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: 4f7aedf00
- Final commit: local commits for stages 1-3 and model service/capabilities/adapter; shared-file edits remain uncommitted in the working tree

## Pre-existing changes

The shared tree already contained uncommitted work from concurrent creative-platform, replay, map-editor, luau capability-registry and camera agents, including modifications to src/luau/luau-script-host.cpp, config/luau/capabilities.json, config/luau/mimita-api.luau and docs/specs/mods/luau-api-reference.md. Those edits were preserved; only the vehicle AI additions listed below were made in shared files, and shared files were not committed to avoid capturing other agents' work.

## Requested behavior

User asked to execute the full 2026-12-16 vehicle AI handoff: exact Whiskers V5 observation encoding, native reusable ONNX Runtime inference, end-to-end decision pipeline, Luau vehicle/model/team/match capabilities, playable bot in Vehicle Freeplay, repeating Lua Vehicle Match, and Gate 1/Gate 2 evidence.

## Decision record

- Problem and observed evidence: the handoff left the 462-value encoder, ONNX runtime, decision pipeline, Luau bindings, bot lifecycle and Vehicle Match unimplemented. Independent module verification was available while the full build was blocked by unrelated files.
- Options considered:
  1. Implement model-specific observation encoding and scheduling natively — rejected because the specification assigns model adapters, observation ordering, normalisation and scheduling to Luau and keeps native ownership generic.
  2. Block on the full integration build — rejected; independent dependency-closed targets verified the encoder, runtime, pipeline and model service first.
  3. Chosen: dependency-closed native encoder + ONNX Runtime C API service + model-neutral Luau capabilities and async ModelService + generated Luau Whiskers adapter.
- Why this option: every engine piece stays model-neutral and reusable, the pinned policy is verified against committed PyTorch/ONNX fixtures, and missing team/match infrastructure can build on the same capabilities.
- Falsifiable check: `python devscripts/module_verify.py whiskers_observation`, `model_runtime`, `whiskers_policy`, `model_service` exit 0 with fixture parity; `luau-api-docs.py --check` and capability registry tests pass; live journal evidence remains the check for gameplay, not yet achieved.
- Rollback: revert the local commits and restore shared files to their prior state; no existing unrelated agent edits were reverted.

## Specification alignment

Specification: docs/specs/gamemodes/vehicle-ai.md (pinned upstream commit c301ec471a6b94c0f61d4256e334f5baef6ecd0d, MIT). Documentation updates record additive observation fields and `vehicle.pads()` needed to produce the pinned observation without model logic in C++. Remaining implementation differs as noted in residuals: adversarial arena heuristic bot/goal code still exists in vehicle-networking.cpp; Vehicle Match, recorder schema and live performance/Gate evidence are not implemented.

## Exact implementation changes

- `src/ai/whiskers-observation.h/.cpp` + fixtures/generator: exact port of upstream ObsBuilder (ball_pred=true, opp_inputs=false) with MiMITA world metres -> canonical uu conversion, team mirroring, pad permutation, ball prediction and control conversion; verified against 6 serialized rl_arena state fixtures (max abs error 4.77e-7).
- `src/ai/model-manifest.h/.cpp`, `src/ai/model-runtime.h/.cpp`, `config/models/whiskers_v5.json`, `models/whiskers_v5/c301ec4.../model.onnx`: manifest/hash validation, dynamic ONNX Runtime CPU C API loading, shared immutable session per model, batch/invalid-input handling; parity against committed fixtures (max abs 1.68e-4, identical argmax actions).
- `src/ai/whiskers-policy.h/.cpp`: end-to-end MiMITA state -> encoder -> inference -> existing action decoder -> VehicleInput-shaped command; 6 fixture cases match pinned PyTorch reference actions and 5 distinct actions.
- `src/ai/model-service.h/.cpp` + test: Luau-facing model cache, independent sessions, async background job worker with non-blocking poll, observation tick, bounded queue, run_for_test; target `model_service` verified.
- `src/simulation/vehicle-ai-types.h`, `src/vehicles/vehicle-script-capabilities.h/.cpp`: native validation layer for vehicle/ball/pad/team/score/mode/ui capabilities and fixed-schema proof events.
- `src/vehicles/vehicle-system.h/.cpp`: controller tickets on spawn, one-owner human/bot claims and release, direct input rejection for bot-owned vehicles, input-gate discard and frozen-input neutralisation before physics.
- `src/luau/luau-script-host.cpp/.h` and `src/game/server-runtime-module.cpp`: Lua bindings for vehicle/ball/team/score/mode/ui/ai capabilities, server tick context vehicle state/nextEntityId, `luau_vehicle_demo` command.
- `config/luau/capabilities.json`, `docs/specs/mods/luau-api-reference.md`, `config/luau/mimita-api.luau`: capability registry entries and regenerated reference/stub (99 entries).
- `scripts/modes/whiskers_adapter.luau` + `devscripts/experiments/vehicle_ai/generate_luau_adapter.py`: Luau observation encoder, action decoder, 15 Hz async inference scheduler and bot control loop.
- `devscripts/module_verify.py`: include-dir snapshot support, run environment support and compiler DLL PATH on test runs.

## Verification evidence

- Independent module targets: `whiskers_observation` (6 cases, 462/462 values, max abs 4.77e-7), `model_runtime` (3 parity cases, max abs 1.68e-4), `whiskers_policy` (6 reference cases, 5 distinct actions), `model_service` (shared cache, independent sessions, async job parity tick=42, invalid requests). All compile and exit 0 under devscripts/module_verify.py.
- Registry: `python devscripts/luau-api-docs.py --check` valid; `python devscripts/quality/test_capability_registry.py` 11 tests OK.
- Build: integration build request `build-request-71b91f3d5ce0` failed pre-worker on stale packet_registry codegen (later fixed by another agent); build-request-9fdabc81db16 exposed two namespace qualification errors in vehicle-script-capabilities.cpp (fixed); build-request-02051c04f051 published generation 1312 (attempt `game-dll-20261216T022715333540Z-849363`, DLL `build/game/generation-1312/game-g1312.dll`, sha256 `5cdc880c...`, status ok, 10 compiled / 758 skipped).
- Live runtime evidence: `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_ai_whiskers_v1.json` passed all 9 assertions in isolated run `20261216_023534` (pinned executable build 2026-12-15T15:49:16.422206Z, pinned game generation 1312, map rl_arena mode 60 vehicle_freeplay). Persisted result `logs/2026-12-16/20261216_023534/scenario-results/vehicle_ai_whiskers_v1-scenario-vehicle_ai_whiskers_v1-3ddc1f2c.json`; server journal `logs/2026-12-16/20261216_023534/server-01/events.jsonl`. Journal proves: model load `vehicle.ai.model_loaded` hashes_ok=true duration_ms=185.18 model_id=whiskers_v5; controller `vehicle.controller.claim` owner_kind=bot owner_id=1001 vehicle_id=2; 236 `vehicle.ai.inference` status=ready jobs (first duration_ms=6.18 tick=1112, subsequent ~1.3-1.7 ms); 228 `vehicle.input.applied` events with 9 distinct controls_hash values; bot vehicle 2 accelerated from spawn (speed 0.003 -> max 8.93 m/s, distance 10.16 m), no `vehicle.input.blocked` for owner 1001 and no process crash. This is real gameplay proof through ordinary VehicleInput; no pose writes are performed by the bot path.

## Residual work and known limitations

- Multi-bot/mixed human teams, `vehicle_bots`/`vehicle_team` commands and model selection validation (Whiskers max 3v3), Luau Vehicle Match, generic touch/goal capabilities (heuristic arena bot/goal code remains), recorder schema, multiplayer, 20-vehicle performance, 100-round soak, full Gate 1 audit and Gate 2 human session are not implemented or not verified.
- Only one bot (orange team, owner id 1001) has been proven live; the Lua adapter's observation encoder has been runtime-exercised (ready inference and varied controls) but not yet parity-diffed against upstream on live-captured states.
- Existing source fixtures are serialized rl_arena map states, not yet captured live gameplay states; encoder parity should be re-run against live-captured state fixtures.
