# TDM authored project map switch on generation 1766

Date: 2026-12-31
Issue: `issue-734b62c71cd1`; parent `issue-df8a47013261`
Rule: `R-TDM-LUAU-LIFECYCLE-01`

Build: generation **1766**, request `build-request-1ee8783f7455`,
attempt `game-dll-20261231T201226248013Z-59dbbd`,
DLL `build/game/generation-1766/game-g1766.dll`.
The build postmortem records 1,018.4 s total, 206-source header fanout and a
953.6 s maximum queue wait; the largest measured cause is header fanout plus
resource contention from concurrent build/test work. The build included the
`project:<id>` map loader changes in
`src/gamemode/map-config.cpp`, `src/game/server-policy-module.cpp`,
`src/network/server-gamemode.cpp`, `src/luau/luau-script-host.cpp` and
`src/engine/engine-tick-net.cpp` plus
`src/gamemode/map-project-id.h`.

## Authored project prepared through the editor

Run **`20261231_201634`** (generation 1764, profile `rpg-grasslands`, launch
mode 82, isolated headless):

1. `creator_template creator_tdm_map_proof_v1 gizmo-playground` emitted
   `map-editor.create.applied` for project `creator_tdm_map_proof_v1`.
2. `editor {"op":"world.create", ...}` created block
   `tdm_map_proof_bridge` at `[10, 0, 3]`, size `[6, 1, 4]`, and emitted
   `editor.request.completed` `ok=true`.
3. `editor {"op":"project.save", ...}` emitted `editor.project.saved` with
   map hash `4f6def7e890a8805d49fcc9b3c6209096ce7ecf65ad51a73e116921e180918cf`.

The project working map is under
`%LOCALAPPDATA%\MiMita\WorldProjects\creator_tdm_map_proof_v1\working\map.json`
with 7 blocks and the template spawnpoint. Journal:
`logs/2026-12-31/20261231_201634/client-01/events.jsonl`.

## Two-client TDM map switch

Run **`20261231_202947`**, profile `tdm-validation`, launch mode 41, starting
map `dust2cyberiav4`, visible, two clients. An external working script
`tdm_project_map_driver.luau` was added through the normal live script
surface and started at tick 4471 (source hash
`9708cb15a075b91b1f64dd68305df1eb796b12c81ddd39d9bb56dac8b80519b5`).

Server timeline from
`logs/2026-12-31/20261231_202947/server-01/events*.jsonl`:

| Tick | Event | Result |
| ---: | --- | --- |
| 5070 | `luau.game.request_map` `project:creator_tdm_map_proof_missing` | `accepted=false`, reason unreadable working map; log still `dust2cyberiav4` |
| 5190 | `luau.game.request_map` `project:creator_tdm_map_proof_v1` | `accepted=true` |
| 5190 | `map.swap.applied` | `map=project:creator_tdm_map_proof_v1`, `base_world=arena1`, `project_id=creator_tdm_map_proof_v1`, `spawn_points=3` |
| 8543 | `luau.game.map_vote_opened` | normal TDM vote after the project-map round |
| 9179 | `luau.game.map_vote_result` | selected `dust2cyberiav4`, reason `plurality` |
| 9180 | `map.swap.applied` | `map=dust2cyberiav4`, `base_world=registered`, `spawn_points=4` |

Client `network.mode.active` history:

- `client-01`: `dust2cyberiav4` at tick 527, then
  `project:creator_tdm_map_proof_v1` at 8243 (phase), 8845 (countdown),
  9071 (active); after the vote returned to `dust2cyberiav4` at 9706.
- `client-02`: `dust2cyberiav4` at tick 810, then
  `project:creator_tdm_map_proof_v1` at 8243/8845/9071, then back to
  `dust2cyberiav4` at 9706.

Screenshots captured during the project-map round on both visible clients:

- `logs/2026-12-31/20261231_202947/client-01/screenshots/882-tdm_project_map_client-01.png`
- `logs/2026-12-31/20261231_202947/client-02/screenshots/3411-tdm_project_map_client-02.png`

Both show the live TDM HUD, network statistics with `GEN: 1766`, the next-map
vote panel (`Next map: dust2cyberiav4`) and the arena base with the project
map loaded. Human visual acceptance of the scene remains separate.

Machine summary:
`docs/evidence/tdm-map-npc/20261231_202947-project-map-switch.json`.

## Remaining limits

- This proves project geometry/config delivery via the existing authoritative
  map-config snapshot and `arena1` base; authored project scripts being
  delivered to remote clients is a separate capability.
- The TDM map vote in this run selected a registered candidate; selecting a
  `project:<id>` candidate through `CONFIG.maps` uses the same request path
  already accepted here but was not separately exercised in this run.
- The final two-client NPC policy run on a pinned post-1766 build remains to
  be recorded.
