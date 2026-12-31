# Luau runtime authored blocks and block-bound triggers — Play Test and two-client proof

Date: 2026-12-31. Issues: `issue-71388a825c56`, `issue-90346cebf5f2`. Rules: `R-LUAU-RUNTIME-BLOCK-01`, `R-LUAU-BOUND-TRIGGER-01`.

## Identity

- Final generation **1752**: `build/game/generation-1752/game-g1752.dll`, SHA-256 `34616635ee0dd367e90a0e2055fbd23512bcefaea8d8529a933c2ee60690964b`, build request `build-request-4a5a5cf97f64`, attempt `game-dll-20261231T074408925251Z-ea51cc`.
- Resident EXE artifact rebuilt for the matching ServerPlayer layout: `2026-12-31T07-40-12.041170Z` (`exe-build-20261231T023924-4be4f2e7`, SHA-256 `D0284707DD94B823377769DCF112C5EB173DE01B7491EBBFB2BC5F740DD4556C`).
- Source: `src/luau/luau-script-host.cpp` (`world.get_block`/`world.set_block`, overlay restore, bound trigger refresh/cleanup, trigger actor fields), `src/map/map-authored-geometry.cpp` (non-colliding authored blocks non-solid in headless collision), `src/network/server-gamemode.cpp` (dedicated-server first joiner receives map config snapshots), `config/luau/capabilities.json`, `docs/specs/mods/luau-scripting.md`.
- Fixture project `game_authoring_luau_blocks_h` (Play Test) with authored `spawn_region` `[25, 0, 2]` size `[8, 8, 4]`, `collision=false`, opacity 0.5; script moves/resizes it to `[25, 6, 2]` size `[8, 8, 4]` after 180 ticks, binds a trigger to `spawn_region`, tracks occupancy, colors red on first player, black on last leave, spawns and immediately removes a `bloodtest_npc` on first touch, rejects invalid writes, and is replaced by a reload probe script.

## Play Test result (generation 1752)

- Scenario `luau_runtime_block_bound_trigger_v1`: **PASS 29/29**, run `20261231_080230`, project `game_authoring_luau_blocks_h`.
  Result: `logs/2026-12-31/20261231_080230/scenario-results/luau_runtime_block_bound_trigger_v1-scenario-luau_runtime_block_bound_trigger_v1-eff598da.json`.
- Journal (`logs/2026-12-31/20261231_080230/client-01/events.jsonl` is the listen-host journal containing server script events):
  - `world.get_block` read `spawn_region` at `[25,0,2]` opacity 0.5 color `[0,0,0,1]` collision false (`luau.block.read`).
  - Negative atomic rejects: `block_missing_probe` -> `block_not_found`; `opacity=2.0` -> `opacity_out_of_range`; `bogus_property` -> `unknown_property:bogus_property` (all `luau.block.update_rejected`, no partial change).
  - `trigger.add({block="spawn_region"})` -> trigger id 1 (`luau.trigger.add` bound true).
  - `world.set_block` move/resize at tick 179: `luau.block.updated` revision 3, changed true, properties `["size","position"]`; bound trigger `luau.trigger.binding.updated` tick 180.
  - Old location inactive: `A-OLD-LOCATION-TOUCH` count 0 (`region.touch_old` absent); new location `luau.trigger.touch` actor 1 player at `[26.7834,2.0452,2.31]` tick 419, `region.touch_new` count 1.
  - Red highlight: `luau.block.updated` revision 4 color `[1,0,0,1]` properties `["color"]`, `region.color_set kind=red ok=1`.
  - Actor spawn lifecycle: `luau.actor.spawn` id 100 `region_spawned_actor` at `[26.5,4,2.31]`; `region.actor_spawned`; `luau.actor.remove` removed true and `region.actor_removed removed=1`. (Immediate removal keeps the armed bloodtest role from damaging the players under test; the earlier generation-1750 run `20261231_071619` also passed 29/29 before removal was added.)
  - Leave/black restore: `luau.trigger.leave` + `region.leave count=0` + `luau.block.updated` revision 5 color `[0,0,0,1]`; `region.color_set kind=black ok=1`.
  - Deleted block: `luau.trigger.binding.missing` block `spawn_region` active false at tick 1093.
  - Reload cleanup: `luau.trigger.removed` (reason reload), `luau.block.overlay_released` (`reason=script_closed`, `restored=true`), `luau.script.reloaded`, and `region.reloaded_probe`.
  - Client authority: `luau.authority.attempt` client context `world.set_block` on `client_probe` (script also logged `client_probe.attempted ok=0`).
- Screenshots: `logs/2026-12-31/20261231_080230/client-01/screenshots/1993-region_old_inactive.png`, `3588-region_red_highlight.png`, `4155-region_black_restored.png`.

## Two-client replication and occupancy proof (generation 1752)

- Isolated two-client run `20261231_080134` with `server-01`, `client-01`, `client-02` on map fixture `config/maps/authored_runtime_region_mp_proof.json` + `assets/maps/authored_runtime_region_mp_proof.glb` and project `authored_runtime_region_mp_proof` (server script context + client probe). Harness result: `C:\Users\guita\AppData\Local\Temp\opencode\runtime_region_result.json` (`errors: []`).
- Journals: `logs/2026-12-31/20261231_080134/server-01/events.jsonl`, `client-01/events.jsonl`, `client-02/events.jsonl`.
- Server script events: `region.moved` tick 179 revision 3 (`properties=["size","position"]`); old-location teleport at `[25,-3,2.31]` produced **0** trigger touches; client-01 at `[23.5,3.0,2.31]` touched tick 750 (`region.touch_new count=1`, red revision 4); actor spawn/remove at tick 750; client-02 at `[26.5,3.0,2.31]` touched tick 1458 (`region.touch_new count=2`, still red, no new color write); client-01 left tick 1595 (`region.leave count=1`, still red, no black write); client-02 left tick 1746 (`region.leave count=0`, black revision 5).
- Both clients applied the authoritative config revisions: client-01 `[3,4,5]`, client-02 `[3,4,5]` via `map.geometry.snapshot.applied`; both had **0** `network.reliable.session-mismatch` events; server had **0** death transitions.
- Client-02 recorded denied `luau.authority.attempt` for `world.set_block` (`server-only-api`).
- Reload cleanup: external script change produced `luau.trigger.removed` (`reason=reload`), `luau.block.overlay_released` (`restored=true`), `luau.script.reloaded`; a post-reload walk produced no ghost trigger touch (`touch_before=2`, `touch_after=2`).
- Screenshots on both clients: client-01 `1454-region_red_client01.png`, `1612-region_red_two_players_client01.png`, `2020-region_still_red_one_left_client01.png`, `2363-region_black_client01.png`; client-02 `1944-region_red_client02_one.png`, `2099-region_red_two_players_client02.png`, `2384-region_still_red_one_left_client02.png`, `2852-region_black_client02.png` under `logs/2026-12-31/20261231_080134/`.

## Limitations

- Human visual acceptance is separate and not claimed.
- The two-client occupancy proof uses teleports to place each client at the region; the Play Test scenario proves normal movement triggering.
- The bloodtest actor is spawned and removed in the same touch callback to keep the test players alive; the spawn/remove lifecycle events are recorded.
