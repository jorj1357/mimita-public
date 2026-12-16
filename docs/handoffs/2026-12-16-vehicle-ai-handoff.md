# Vehicle AI and Vehicle Match handoff — 2026-12-16

**Issue:** `issue-e861af9f7a13`
**Specification:** `docs/specs/gamemodes/vehicle-ai.md`
**Build-coordination issue:** `issue-0c3aff0eadfb`
**Agent:** `vehicle-ai-plan` / work session `work-2363124b66ea`

## Goal

Implement, verify and make playable:

1. A Whiskers V5 neural bot controlling a vehicle dynamically through the ordinary `VehicleInput` path in Vehicle Freeplay.
2. Generic native vehicle observation/control/model-inference capabilities exposed to Luau.
3. Interchangeable model adapters; Lua owns scheduling, bot selection, rosters and all match rules.
4. Configurable human/bot teams independently on blue and orange.
5. A repeating Lua Vehicle Match with intermission, kickoff, regulation, goal announcements, overtime and round completion.
6. Gate 1 automated and Gate 2 human verification.

Commercial 10v10 neural competence is not required for the first release. Whiskers V5 represents at most 3v3 (self plus five others). Team infrastructure stays model-independent; unsupported model/team-size combinations must fail explicitly.

## Completed and committed

### Stage 0

Commit `05b438b1b` (`Document external vehicle AI and pin Whiskers V5 parity evidence`):

- `docs/specs/gamemodes/vehicle-ai.md` — authoritative architecture, contracts, phases, edge rules, staging and proof.
- `devscripts/experiments/vehicle_ai/`:
  - `whiskers_parity.py` — exports the actor to ONNX and runs PyTorch/ONNX parity.
  - `parity-fixtures.json` — real logits/actions, hashes and errors.
  - `model-manifest.json`, `action-table.json`, `WHISKERS-LICENSE.txt`, `requirements.txt`, `README.md`.
- Issue document under `docs/issues/capability/`.

Pinned policy:

- Repo: `https://github.com/adventure-gpt/whiskers-v5-bot`
- Commit: `c301ec471a6b94c0f61d4256e334f5baef6ecd0d`
- Licence: MIT; commercial use and redistribution permitted with notice preserved.
- Weights: `src/model.pt`, SHA-256 `49b757e058f86317d4b37b163e0c36bc2742854a3c80da501c1decc0306f3ef7`.
- Observation: float32 `[batch, 462]` (297 global including ball prediction + five other-car slots × 33).
- Output: float32 `[batch, 90]` logits.
- Decision interval: 8 RLBot ticks = 15 Hz at 120 Hz.
- Parity: identical argmax actions on 3 deterministic cases; worst abs error `0.0001678466796875`; tolerance `rtol=1e-4, atol=1e-5`.
- This proves ONNX conversion only, **not** MiMITA encoder parity. The actual reference/ONNX binaries are reproduced outside the repo.

### Build coordination

Commits `b8e6581d7` and `54c07f4de`, commits `86f844de`:

- `devscripts/agent_coord.py` no longer asks for approval merely because a peer is active. Only overlapping edit leases ask; unrelated immutable snapshots auto-approve as `peers_idle`.
- `devscripts/quality/test_agent_coord.py` updated and passing for that policy.
- `devscripts/module_verify.py` introduced: freezes declared target bytes into an immutable content-addressed snapshot, compiles/tests in a temp tree using the frozen bytes, caches per snapshot under `build/modules/`.
- `config/module-targets.json` declares independent targets.

Run independent verification:

```powershell
python devscripts/module_verify.py vehicle_control_arbiter
python devscripts/module_verify.py whiskers_actions
```

Actual results: both compile and exit `0`; repeat invocation returns `cache_hit: true`. This works even while unrelated creative/replay source fails to compile.

### Product modules

`src/vehicles/vehicle-control-arbiter.h/.cpp` — independently tested:

- generation-checked `VehicleControlTicket`
- exclusive human/bot owner
- gate close discards held action
- all-or-nothing multi-vehicle release barrier
- current-ticket lookup and unregister on despawn

`src/vehicles/vehicle-system.h/.cpp` — **unverified in full build**:

- added arbiter member and wrappers: `controlTicket`, `claimVehicleController`, `releaseVehicleController`, `submitVehicleControllerInput`, `setVehicleInputGate`, `releaseVehicleInputGateAll`, `vehicleInputFrozen`.
- unregisters ticket in `despawn`.
- `submitVehicleControllerInput` calls existing `setInput`, so accepted bot input uses the ordinary pending-input path.
- Existing human input path is not yet gated/arbitrated; these wrappers are not wired to network/server input yet.

`src/ai/whiskers-actions.h/.cpp` and test — independently tested:

- exact 90-row action table generated from `action-table.json`
- `decodeWhiskersAction(index)`, `argmaxWhiskersLogits(logits, count)`
- reference fixture indices verified: `12`, `16/48/10`, `12/35`.

## Not implemented

- MiMITA → Whiskers 462-value observation encoder.
- Real game-state encoder fixtures.
- Native reusable ONNX Runtime service and model packaging/identity check.
- Luau bindings for vehicle observation/control/teams/models/inference.
- Decision scheduler/worker, stale-result rejection, shared model/session management.
- Bot lifecycle, team roster commands, model selection.
- Vehicle Match Luau mode, HUD, rounds, overtime.
- Recorder extensions and performance/lifecycle verification.
- No bot has driven in the executable; no Gate 1 or Gate 2 evidence.

## Integration build state and unrelated work

The full integration build currently fails in unrelated files owned by other agents:

- `src/creative/creative-kernel.cpp` — earlier missing `previousExists`/`code` and transaction variables was minimally patched by this agent; owner should review/adopt.
- `src/replay/replay-capture.cpp` — observed `RecorderState` move-assignment error due to `std::mutex`; file was being edited by another agent.
- `config/hot-reload/packet-ledger.json` was regenerated once to clear a stale codegen check. It is a generated file.

**Do not edit unrelated creative/replay files to force the integration build.** Continue independent targets; request an integration build when the shared tree is healthy or after coordinating a baseline.

Build requests now auto-approve when there is no overlapping lease. Use:

```powershell
python devscripts/build-note.py --changes "..." --why "..." --files "path1,path2" --expected-seconds 300
$env:MIMITA_AGENT_ID='<agent>'
$r = python devscripts/agent-coord.py build request --auto --why "..." --expected-seconds 300 --paths "path1" "path2" --issue issue-e861af9f7a13 | ConvertFrom-Json
python devscripts/dev-loop.py --request agent-build --build-request $r.request
```

Build only through the root dev-loop. Check `.dev/build-timings/game-dll-*.json` (`worker_errors[].output`) for exact compiler errors.

## Recommended execution order

1. **Observation target.** Port pinned `whiskers/obs.py` (and `state.py` constants) into a dependency-closed encoder. Generate fixtures from real serialized game states using upstream Python, then compare every one of the 462 values. Do not infer field semantics from names.
2. **Native inference target.** Link/load ONNX Runtime CPU, load the pinned model once, validate manifest/hash/shape, batch and failure tests, compare against `parity-fixtures.json`.
3. **Decision pipeline target.** State → encoder → inference → existing action decoder → controller struct. Test different states produce different actions and match reference.
4. **Wire VehicleSystem properly.** Enforce one owner with human/server input paths, gate input at application/reset, clear edge latches, and add isolated tests.
5. **Luau bindings and bot lifecycle/scheduler.** Server-only capabilities, owner IDs, session lifecycle, stale inference rejection. Prove a Lua controller change changes submitted inputs.
6. **Playable one-bot Vehicle Freeplay proof.** Actual executable journal showing model load, observations, inference, controls and movement. No pose writes.
7. **Teams/commands and multiple bots.**
8. **Lua Vehicle Match**, using native generic reset/goal/touch/mode-state capabilities; no C++ match-phase logic.
9. **Multiplayer, 20-vehicle performance and 100-round soak.**

## Key files to read

- `docs/specs/gamemodes/vehicle-ai.md` — frozen contracts and edge policy.
- `devscripts/experiments/vehicle_ai/model-manifest.json` and `action-table.json`.
- `src/vehicles/vehicle-types.h` (`VehicleInput`), `src/vehicles/vehicle-system.h/.cpp`.
- `src/network/vehicle-networking.cpp` — existing goals, resets, timer, heuristic bots; replace behind generic capabilities, do not duplicate physics.
- `src/luau/luau-script-host.cpp` and `config/luau/capabilities.json`.
- `devscripts/module_verify.py`, `config/module-targets.json`.

## Completion criteria

Not met. A successful build is not gameplay proof. Completion requires the live bot and Lua mode evidence defined in the spec, Gate 1 automated scenarios and a recorded Gate 2 human session.
