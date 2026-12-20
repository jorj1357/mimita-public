# NPC Luau movement-input slice — Gate 1 evidence summary (2026-12-20)

Issue `issue-b3d7a9a0efb8`; rule `R-NPC-MOVE-01` in
`docs/specs/npc-behavior/npc-behavior.md`; user request 2026-12-20: prove a
new NPC movement script can be attached to a living NPC, edited during play and
change its movement without rebuilding or respawning, using shared native
physics/collision and without legacy behavior preset dependencies.

Scope proven: one server Luau movement policy script (`npc-move-policy`,
project `npc-luau-move-proof`) drives one living TDM NPC (`actor 200000`,
map `atdm`, generation 1410) through the new generic
`npc.set_move_input`/`npc.clear_move_input` capability. Perception, targeting,
combat, team policy and the full Luau game package remain subsequent slices.

## Pinned candidate

| Item | Value |
|---|---|
| EXE artifact | `2026-12-19T19:36:28.782358Z` |
| Game DLL | generation `1410`, sha256 `85126b03138b881f4d865eb7dc75bf8441cc979d72ec6da8139a8bc92b59afb2` (`build/game/generation-1410/game-g1410.dll`) |
| Build request / attempt | `build-request-a5379e09138e` / `game-dll-20261220T063705129028Z-46b82d` |
| Profile | `devscripts/dev-profiles/npc-luau-move-proof.json` (launch mode 31, `team_deathmatch`, map `atdm`, `npc_count 1`, `weapon_set 15`) |
| Project / script | `%LOCALAPPDATA%/Mimita/WorldProjects/npc-luau-move-proof` / `npc-move-policy` |
| Driver | `python devscripts/scenarios/npc_luau_move_driver.py --phase {positive,mutation} --build-id 2026-12-19T19:36:28.782358Z --game-generation 1410` |
| Positive run | `20261220_065441` — `docs/measurements/20261220_065441-npc-luau-move-gate1-positive.json` (`verdict PASS`) |
| Mutation run | `20261220_065639` — `docs/measurements/20261220_065639-npc-luau-move-gate1-mutation.json` (`verdict PASS`: deliberate failure fails, restore passes) |
| Measurements | `docs/measurements/20261220_065441-server-tick.json`, `docs/measurements/20261220_065441-move-events.json` |

Journals: `logs/2026-12-20/20261220_065441/server-01/events.jsonl`,
`logs/2026-12-20/20261220_065639/server-01/events.jsonl` (and client/dev-loop
journals in the same run directories).

## Positive run assertion results (all PASS)

Policy revisions: v1 `a62d7b4c…` (phases `{x=1,y=0}` then `{x=0,y=1}`), live
edit to v2 `8c1fa840…` (phases `{x=-1,y=0,dash=true}` then
`{x=0,y=-1,jump=true}`), invalid syntax, repaired v3 `e17af24f…` (same v2
policy, new revision).

| Assertion | Evidence |
|---|---|
| `NPCMOVE-LOAD-01` | `luau.script.loaded` `npc-move-policy` hash `a62d7b4c…` tick 0 |
| `NPCMOVE-INPUT-01` | first accepted input row: actor 200000, decision 9, request `(0,1)`, hash `a62d7b4c…` (decision ids 1-5 were rejected `unknown_actor` at ticks 600-604 before `NpcSystem` adopted the actor listed by `world.find_actors`) |
| `NPCMOVE-APPLIED-01` | `npc.move-input.applied` actor 200000 decision 9 tick 880, pos `(-12.69,-114.36,283.02)`, velocity `(0,0,0)`, same source hash |
| `NPCMOVE-MOVE-01` | `npc.move-input.outcome` decision 9 `replaced` tick 960: request `(0,1)`, net `(9.09,11.39,0.95)`, dot with request 11.39, applied_ticks 19, path 16.13 units |
| `NPCMOVE-EDIT-01` | live save 06:55:14.398Z → `luau.script.reloaded` `a62d7b4c… → 8c1fa840…` tick 1033, `reload_latency_ms=16.0`, save-to-activation **68.1 ms** |
| `NPCMOVE-EDIT-INPUT-02` | accepted H2 decision 11, actor 200000, request `(-1,0)`, `dash=true` |
| `NPCMOVE-EDIT-APPLIED-02` | `npc.move-input.applied` decision 11 tick 1034, `source_hash=8c1fa840…`, `dash=true` |
| `NPCMOVE-EDIT-MOVE-02` | outcome decision 11 `replaced` tick 1123: request `(-1,0)`, net `(-25.27,-16.46,0.61)`, dot with request 25.27, applied_ticks 90, path 33.80 units — movement reversed by live edit while same actor id stayed alive |
| `NPCMOVE-EDIT-JUMP-02` | next H2 applied row decision 12 tick 1124 with request `(0,-1)`, `jump=true`, same actor |
| `NPCMOVE-ROLLBACK-01` | invalid syntax save 06:55:16.023Z → `code_editor.live_reload.rejected` reason `external_compile_error` (`scripts/npc-move-policy.luau:6:23`), `active_hash=8c1fa840…`, zero move-input rows with bad hash |
| `NPCMOVE-ROLLBACK-02` | H2 revision continued emitting events after rejection (tick 1153) |
| `NPCMOVE-REPAIR-01` | repaired save 06:55:16.593Z → reload `8c1fa840… → e17af24f…` tick 1165, `reload_latency_ms=13.0` |
| `NPCMOVE-REPAIR-02` | decision 13 under `e17af24f…` applied tick 1166 with `dash=true`, outcome `replaced` tick 1255 request `(-1,0)`, net `(-36.67,-14.71,-1.69)`, dot 36.67 |
| `NPCMOVE-IDENTITY-01` | actor 200000: 1 `npc.spawn.resolved` row, 0 `npc.respawn` rows across the whole edit sequence |

Bounded trace in the positive journal: `luau.world.npc_move_input` 10,
`luau.world.npc_move_input.rejected` 5 (ticks 600-604), `npc.move-input.applied`
7, `npc.move-input.outcome` 9, `luau.script.reloaded` 2,
`code_editor.live_reload.rejected` 1, `luau.api.call` 85; no per-tick input
events.

## Mutation run (deliberate wrong-direction policy)

Policy `mut-wrong-direction` requests `(1,0)` (+x) while the accepted movement
policy direction is `(-1,0)`. Accepted/applied decision 7 under the mutation
hash moved net `(+13.68,+0.05)` over 32 applied ticks; the assertion
`NPCMOVE-MUTATION-MOVE-01` expecting ≥4 units in the authored -x direction
**fails as intended** (dot with expected `-13.68`). Restoring valid policy
`e17af24f…` reloads and decision 9 moves net `(-6.97,+2.77)`, dot 6.97; restore
assertions pass.

## Measurements and known gaps

- `luau.script.reloaded.reload_latency_ms`: n=2, 13 and 16 ms; measured
  save-to-activation 68.1 ms.
- `performance.server-tick-window` (n=24 windows, whole run including startup):
  `total_avg_ms` p50 5.09 ms, p95 13.59 ms, max 154.4 ms; `total_p95_ms` p50
  11.15 ms, p95 34.72 ms; `total_max_ms` max 6124.7 ms (startup
  map/navmesh/roster ticks). Clean in-experiment tick windows are still needed.
- One `luau.tick.budget_exceeded` at tick 960 (`ms=8.0`, `budget_ms=4.0`)
  during the live-edit/reload window; the server did not stall on that tick.
- Native movement policy code above the input boundary still evaluates before
  the script-owned input replaces it (side effects/aim/state machine remain
  native until later phase-4 slices remove them); the script input path itself
  skips `NpcBrain::decide`/`ActorIntentAdapter`/behavior presets.
- The first positive v1 phase showed extra lateral components from residual
  spawn/native velocity (v1 request `(0,1)` net `(9.09,11.39)`); direction and
  magnitude still followed the authored input, and by the v2 edit applied
  velocity was zero and net displacement reversed cleanly.
- `world.find_actors` lists an actor before `NpcSystem` adopts it for
  `set_move_input`/`request_goal` (5 retries here); either expose requestable
  state or keep documenting the retry contract.
