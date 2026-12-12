# Octane render JSON does not update in the live game

## Task and identity

- User request: “C:\mimita-v9\config\vehicles\octane_rl.json  how to amke it have the box again  or the fields work bc  i cant it wont change them  matbe make handoff doc  can u make handoff doc to sovle this with another agent”
- Coordination agent/session: `octane-render-json-handoff` / `session-c365fa45ae83`.
- Date: 2026-12-11 UTC.
- Checkout: `C:\mimita-v9`, branch `codex/creative-studio`.
- Parent issue: `issue-9a83c12db29a`; user context: `ctx-40dc3e69dd24`.
- Rule/spec: `R-RL-COLLISION-VISUAL-01`, `docs/specs/vehicles/vehicles.md` §29.

## Current evidence and likely cause

The render-shell code/config edits from the prior activation exist in the shared source tree, but the current runtime is pinned to an older published artifact:

- Root dev-loop reports `source_generation=65`, `latest_successful_source_generation=20`, `build_status=published_stale`, `batch_pending=true`, `batch_generation=65`.
- Published build ID: `2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f`; artifact `2026-12-10T19-09-50.806543Z`; game DLL generation 1192.
- Live run `20261211_002545` is on `rl_arena` / `vehicle_freeplay`. Server PID 24764; client PID 26028. It is a real connected run; do not stop or replace it unless the owner explicitly asks or coordination confirms it is abandoned.
- Exact journals: `logs/2026-12-11/20261211_002545/server-01/events.jsonl` and `logs/2026-12-11/20261211_002545/client-01/events.jsonl`.
- `evidence-watch list --json` returned no processes at initial discovery, but `dev-loop --list-instances` and `evidence-watch show 20261211_002545 --json` then confirmed the run; use the latter pinned manifest as authority.
- The client journal contains no `vehicle.render_config.applied` or `vehicle.config.saved` event. Its journal reports the old artifact/build identity. This means the absence of the new event is consistent with the stale binary and does not, by itself, prove the JSON parser is broken.

Source inspection confirms:

- `config/vehicles/octane_rl.json` currently selects a Skyline GLB with non-empty `renderShell`, and transform values are identity (`renderOffset=[0,0,0]`, `renderRotationEuler=[0,0,0]`, `renderScale=[1,1,1]`).
- `src/vehicles/vehicle-system.cpp::applyVehicleRenderShell` maps a non-empty `renderShell` to the GLB and `renderModel=true`; an empty `renderShell` maps to `generated:vehicle-box` and `renderModel=false`.
- `VehicleConfigRegistry::pollReload` watches JSON modification times. `VehicleSystem::pollReload` is called from `src/engine/engine-tick-setup.cpp` and `src/network/vehicle-networking.cpp`; the source path is intended to reload JSON and reapply transforms to existing vehicles.
- The previous session queued build request `build-request-603eaff48f12` and later superseded it when the dev-loop endpoint failed. It has no build attempt. Current status now shows a functioning root loop and a different pending batch; inspect current approvals/batch before taking any build action. Do not revive a superseded request blindly.

**Most likely diagnosis:** the running executable predates the implementation, so it cannot render the new GLB transform or emit its proof event. This is strongly supported by the published/source generation mismatch. The subsequent build and live JSON-edit proof are still required to confirm it.

## Current behavior and user-facing option

- To restore the generated box in the source config, set:
  `"renderShell": ""`
- Keep the three transform fields if desired; with an empty shell path the generated box is selected, so render-shell transforms have no visible mesh to transform.
- To keep the Skyline GLB and tune its appearance, use the fields below, then let the JSON reload path apply them to an already-spawned vehicle:
  - `renderOffset`: local metres `[X forward, Y right, Z up]`
  - `renderRotationEuler`: local degrees `[X, Y, Z]`
  - `renderScale`: per-axis multiplier on the automatic fit; `[1,1,1]` is unchanged
- Do not modify collision dimensions or wheel hubs to make the visible GLB line up. They are simulation inputs, not mesh presentation controls.

## Ordered continuation steps

1. Read `AGENTS.md`, `docs/ROUTER.md`, this handoff, `docs/specs/vehicles/vehicles.md` §29, `docs/specs/vehicles/rocketsim-parity.md`, `docs/workflows/runtime-scenario-validation.md`, and the prior changelog `docs/changelog/2026-12-10/20261210_2258-octane-live-render-shell-json.md`.
2. Run `agent-coord sync`, inspect board/leases and `dev-loop --status --json`. Keep the existing run untouched. Check whether batch generation 65 is already sealed, building, or pending and whether these paths are part of its manifest.
3. Verify the exact config path the running process resolves and the vehicle template ID used by the spawned car. Preserve the current live test state.
4. Ensure the current root dev-loop build train includes all required render-shell paths: `src/vehicles/vehicle-types.h`, `src/vehicles/vehicle-config.cpp`, `src/vehicles/vehicle-system.cpp`, `src/physics/physical-entity.h`, and `src/physics/physical-entity.cpp`. Follow the current integration-train/build approval rules and existing build notes; do not compile directly or create a second loop.
5. After a current artifact is published, launch an isolated `rl_arena` / `vehicle_freeplay` proof run using the root dev-loop so the existing run remains intact. Record its build ID, generation, run ID, PID, and exact journal paths.
6. Change exactly one render field at a time while the car is already spawned. Confirm a `vehicle.render_config.applied` event reports the changed value and revision. Capture visible before/after evidence. Confirm same-tick collider and wheel data do not change.
7. If transform edits still do nothing, trace the first missing step: file timestamp detection → successful JSON parse/revision increment → template lookup → reapply event → `drawPropModel` consumes `modelRender*` → visible GLB transform. Add bounded owner diagnostics only at the first missing step.
8. If user prefers the box, set `renderShell` to empty, reload the template, and visibly prove `generated:vehicle-box` is rendered. Do not assume a JSON save alone proves reload or display.
9. Update the issue with findings and measured evidence; add exactly one final changelog for that agent activation and validate it. Mark `octane-render-transform-live` proof verified only after the live journal and visible check pass.

## Acceptance criteria

- Setting `renderShell` empty restores the generated box in a live, current-build run, or the user accepts continued Skyline mesh use.
- A non-identity edit to each of offset, rotation, and scale changes the visible shell without restarting the game process.
- Journal event `vehicle.render_config.applied` reports each active value and confirms `physics_unchanged=true`.
- Collider, wheel query origins, mass, and physics state remain unchanged by shell transforms.
- Build evidence, runtime journal evidence, and human visual acceptance are reported separately.

## Ownership and safety

- The prior render-shell source/config/spec edits are shared checkout work and remain unbuilt in the recorded current artifact. The prior session had preserved unrelated edits in `src/vehicles/vehicle-system.cpp`, `src/physics/physical-entity.cpp`, and `config/vehicles/octane_rl.json`; inspect the diff and edit journal before touching them.
- Handoff file owner: current session `octane-render-json-handoff`; next owner is the new top-level agent started from this document.
- No active file lease was observed for the next agent's likely source paths at handoff creation. Recheck before editing.
- The previous stale run from 2026-12-10 is not the current run. Current live run is `20261211_002545`; preserve it.
- The latest successful artifact is stale. Do not claim the render fields work or that the box has been restored until a current runtime run proves it.
- Build self-repair/cache quarantine: not invoked; there is no evidence of a cache link fault.

## Update 2026-12-11T01:15Z — cause confirmed, box verified live

- The render code was already published before this update: game DLL generation
  1195 (00:48:09Z) and 1197 (01:02:44Z) contain `renderOffset`,
  `renderRotationEuler`, `renderScale`, `vehicle.render_config.applied`, and
  `generated:vehicle-box`. The "generation 65" in the diagnosis above is the
  pending whole-source EXE batch, not the render implementation.
- The live run `20261211_002545` is on DLL 1192 (its journal reports
  `generation:1192`). It started 00:25:47Z, before the 00:34:35Z config save and
  before reapply-on-reload existed. That process cannot hot-apply render-shell
  changes; the old client PID 26028 kept `render_model:true` after the save.
- Proof run `20261211_010934` (EXE artifact `2026-12-10T19:09:50.806543Z` +
  game DLL 1197, `vehicle-freeplay`, launch mode 60):
  - empty `renderShell` -> `vehicle.render.local` `render_model:false`,
    `local_triangles:12` (generated box);
  - non-empty shell -> `render_model:true` plus `vehicle.render_config.applied`
    revision 2, `physics_unchanged:true`;
  - `renderOffset [0,0,0.5]` -> applied event reports it, revision 3;
  - restore empty shell + identity -> applied revision 5, box again.
  No restart between saves.
- No build is needed for the render change. The shared run restart is queued in
  the dev-loop and waits for a current EXE build of the 67-path pending batch.
  The isolated proof run remains online for visual confirmation.
- Proof task `task-proof-a5428f5793c5` = `runtime_proven`.
- Journal: `logs/2026-12-11/20261211_010934/client-01/events.jsonl`.
- Owner of this update: `octane-render-live-fix` (session `session-8cffb9d01c9c`).

## Useful commands

```powershell
python devscripts/agent-coord.py sync
python devscripts/dev-loop.py --status --json
python devscripts/dev-loop.py --list-instances
python devscripts/evidence-watch.py show 20261211_002545 --json
```
