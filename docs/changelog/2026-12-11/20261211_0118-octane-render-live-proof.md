# Octane render shell live proof on current game DLL

- UTC: 2026-12-11T01:18:00Z
- Owner: `octane-render-live-fix` (session `session-8cffb9d01c9c`)
- Issue: `issue-9a83c12db29a`
- User context: `ctx-8cff90ec0517` (continuation of `ctx-40dc3e69dd24`)
- Rule: `R-RL-COLLISION-VISUAL-01`
- Status: box verified live; live JSON transforms verified; no build run

## Problem and observed evidence

The user reported that `config/vehicles/octane_rl.json` would not restore the
Octane's generated box and that the render fields did not change anything in the
live game.

Direct observations:

- The config already contained `"renderShell": ""` at line 71 (saved
  00:34:35Z); the empty value selects `generated:vehicle-box`.
- Live run `20261211_002545` (server PID 24764, started 00:25:47Z) loaded game
  DLL generation **1192**. Its journal reports `generation:1192` in
  `collision.hot-correction` and `npc.phase-window`. Binary string inspection of
  `game-g1192.dll` found `renderShell` but zero occurrences of `renderOffset`,
  `renderRotationEuler`, `renderScale`, or `vehicle.render_config.applied`, and
  it has no reapply-on-reload path. The old client PID 26028 kept
  `vehicle.render.local render_model:true` (GLB) after the empty-shell save.
- Published `game-g1195.dll` (00:48:09Z) and `game-g1197.dll` (01:02:44Z)
  contain all three transform field names, `vehicle.render_config.applied`, and
  `generated:vehicle-box`.
- The handoff's statement that the render changes were "in generation 65" was
  wrong: 65 is the pending whole-source/EXE batch, not the game DLL.

## Changed paths

| Changed source/config path | Purpose |
|---|---|
| `config/vehicles/octane_rl.json` | Temporarily switched the shell to the Skyline GLB and offset it, then restored `"renderShell": ""` and identity transforms. Final content is the empty shell. No net config change from this activation. |
| `docs/handoffs/2026-12-11-octane-json-render-shell-handoff.md` | Added the confirmed cause, corrected generation claim, proof run, and proof-task result. |
| `docs/changelog/2026-12-11/20261211_0118-octane-render-live-proof.md` | This record. |

# Decision record

- Problem: the live Octane did not show the box and JSON transforms appeared
  inert, while the source and published DLLs already contained the feature.
- Options considered:
  - Request a new build immediately. Rejected because generation 1195/1197
    already contains the render code; a build would not change the result and
    the pending 67-path batch belongs to other agents.
  - Restart the shared run directly. Rejected by the dev-loop, which correctly
    waits for a current EXE source build; the shared EXE artifact predates the
    dirty tree.
  - Start an isolated run pinned to an already published game generation and
    exercise the JSON path there. Chosen because it preserves the shared run and
    isolates the render variables.
- Chosen option: start `vehicle-freeplay` test run `20261211_010934` on EXE
  artifact `2026-12-10T19:09:50.806543Z` and game DLL generation 1197, then
  prove empty shell, GLB shell, and a non-identity offset by live JSON saves.
- Why this option: the running process, not the config, was stale. The pinned run proves the
  current code path without a compiler or a shared-run restart.
- Falsifiable check: if the empty shell were still ignored, the client journal
  would keep `render_model:true` and the transform saves would not emit
  `vehicle.render_config.applied`; both behaved as the spec requires.

## Validation and limits

- Runtime proof: run `20261211_010934`, client PID 11960, journal
  `logs/2026-12-11/20261211_010934/client-01/events.jsonl`.
  - Empty shell: `vehicle.render.local` `render_model:false`, `shape:1`,
    `local_triangles:12` (generated box).
  - Skyline shell saved: `vehicle.render_config.applied` revision 2 with
    `physics_unchanged:true`; `vehicle.render.local` `render_model:true`.
  - `renderOffset [0.0,0.0,0.5]` saved: applied event revision 3 reports
    `render_offset [0.0,0.0,0.5]` and `physics_unchanged:true`.
  - Restored empty shell + identity: applied event revision 5; box again.
  - No process restart between saves.
- Proof task `task-proof-a5428f5793c5` (`octane-render-transform-live`) is
  `runtime_proven` against generation 1197 and the journal above.
- Build: no compiler or build was run; the render code was already published in
  game DLL generations 1195 and 1197.
- Limit: the shared run `20261211_002545` still executes DLL 1192. Its queued
  dev-loop restart waits for a current EXE build of the pending 67-path batch.
  This activation did not build or replace the shared run.
- Limit: the transform visuals were verified by journal (`render_model`,
  `render_offset`, applied events); human visual acceptance of the box is
  pending the user looking at the isolated run.
