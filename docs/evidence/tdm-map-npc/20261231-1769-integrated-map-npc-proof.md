# Integrated TDM authored-project map and NPC policy proof — generation 1769

Date: 2026-12-31
Issues: `issue-734b62c71cd1`, `issue-df8a47013261`
Rules: `R-TDM-LUAU-LIFECYCLE-01`, `R-TDM-LUAU-NPC-01`

## Exact identities

- Final generation: **1769**, build attempt
  `game-dll-20261231T204101346715Z-316b4f`, request
  `build-request-77600e2a1fd5`, DLL
  `build/game/generation-1769/game-g1769.dll`, SHA-256
  `7be76b39458ad52232b479db439c347a5a4ffec3f488637490f69f8e7eb63666`.
- Same build/run proof: **run `20261231_204522`**, profile `tdm-validation`,
  launch mode 41, map `dust2cyberiav4`, visible, two clients
  (`client-01`, `client-02`, added by the operator harness).
- Server TDM main script hash in the journal:
  `d5b0c28c027d622a865a3e6ba0494b81944d5388f2d8f150d608df07896f820d`
  (`scripts/modes/tdm/init.luau`, including the request_goal NPC policy and
  the animation owner's preserved partial-claim/death-hold/whole-roster edits).
- Live proof driver script added through the working-project script surface:
  `tdm_project_map_driver.luau`, hash
  `9708cb15a075b91b1f64dd68305df1eb796b12c81ddd39d9bb56dac8b80519b5`.
- Authored project: `creator_tdm_map_proof_v1`, prepared in run
  `20261231_201634` from `gizmo-playground` plus the editor-created block
  `tdm_map_proof_bridge` at `[10,0,3]` size `[6,1,4]`, saved map hash
  `4f6def7e890a8805d49fcc9b3c6209096ce7ecf65ad51a73e116921e180918cf`.

## Map selection proof (same run)

Server journal `logs/2026-12-31/20261231_204522/server-01/events*.jsonl`:

- `luau.game.request_map` for `project:creator_tdm_map_proof_missing` was
  rejected (`accepted=false`, unreadable `working/map.json`) and the map
  stayed `dust2cyberiav4`.
- `luau.game.request_map` for `project:creator_tdm_map_proof_v1` was accepted.
- `map.swap.applied` recorded `base_world=arena1`, `project_id` and
  `spawn_points=3` for `project:creator_tdm_map_proof_v1`.
- Both clients logged `map-entity.loaded` for the project map (local base then
  `remote_snapshot=true` from the authoritative map-config snapshot),
  `network.client.map.loaded` with `required_map_id=project:creator_tdm_map_proof_v1`
  and `result=ok`, and `network.client.map.ready_sent`; each client then
  spawned and applied authoritative state on the new map.
- Screenshots (both captured on the project map while TDM was active):

  - `logs/2026-12-31/20261231_204522/client-01/screenshots/1225-tdm_project_map_client-01.png`
  - `logs/2026-12-31/20261231_204522/client-02/screenshots/2444-tdm_project_map_client-02.png`

  Client-01 shows `GEN: 1769`, TDM HUD `RED 0 / 30 BLUE 0 / 30`, the arena1
  grid base and the authored project map active; client-02 shows the same TDM
  HUD/map with its own player and a different view of the project map.

Machine summary:
`docs/evidence/tdm-map-npc/20261231_204522-project-map-switch.json`.

## NPC policy proof (two clients)

From the same run `20261231_204522` over server ticks through 12,532:

- nearest-neighbor samples 10,372; p01 **1.718 m**, p05 **2.554 m**,
  median **14.580 m**, min 0.207 m;
- nearest-neighbor samples below 1.2 m: **28 / 10,372 (0.27%)**;
- distinct 4 m goal cells **550**, distinct nav-result cells **126**;
- `npc.corner-stuck` **0**, `npc.movement-progress-failed` **22**,
  `npc.stuck-recovery` **3**;
- `npc.stuck-episode` **150** recovered wall-contact episodes, median net
  displacement **8.255 m**, p10 **3.270 m**, only **7** episodes below 2 m
  (not unresolved-stuck events; see baseline note);
- script detours **20**.

For the equal-window comparison on the same policy script, see the two-client
generation-1767 run `20261231_203751` (11,760 ticks):

| Metric | Baseline 1764 run 20261231_200430 | Policy 1767 run 20261231_203751 |
| --- | ---: | ---: |
| nearest p01 / p05 / median | 0.816 / 1.467 / 5.426 m | 1.513 / 2.005 / 5.872 m |
| samples below 1.2 m | 295 / 16,117 (1.83%) | 71 / 19,745 (0.36%) |
| distinct 4 m goal / nav cells | 310 / 69 | 622 / 181 |
| `npc.corner-stuck` | 43 | 5 |
| `npc.movement-progress-failed` | 306 | 57 |
| `npc.stuck-recovery` | 165 | 11 |
| script detours | 0 | 57 |
| `npc.stuck-episode` (recovered) | 59 | 325 (p10 displacement 2.607 m) |

The policy moves long-range approach to Luau-chosen ring sectors submitted
through `npc.request_goal` (native navigation computes the path) and keeps
bounded `npc.set_move_input` only for close-range orbit. Full counters are in
`docs/evidence/tdm-map-npc/20261231_203751-two-client-policy-1767.json` and
`docs/evidence/tdm-map-npc/20261231_204522-two-client-map-and-policy-1769.json`.

## Limits

- Screenshots are visual evidence for the human to review; human visual
  acceptance is still a separate Gate 2 decision.
- The project map was loaded through the Luau `game.request_map` path with a
  runtime driver script, not through a populated menu map picker selecting
  `project:<id>` as a vote candidate. `CONFIG.maps` already accepts a
  `project:<id>` string and uses the same request path; the picker/catalog
  listing remains open.
- Remote delivery of the authored project's own scripts (as opposed to the
  TDM mode script and map config) remains separate.
