# issue-c226a8a88ddd: Curated quick-play mode presets with clear one-button launch

## Human report (verbatim, immutable)

> with a big green start/play button on that mode and a thumbnail and stuff like
> 
> fun coutner strke + dust2cberiav4 with npcs enabled, thumbnail, title like fun counter stirke, description like  coutner struke but no speed limit and instant respawn  win by defusing or preventing a bomb explode  or explode the bmob
> 
> tdm + dust2cberiav4  ncps enabled
> 
> tdm + tdmtest3 map npcs enabled
> 
> funworld3 + survive the disasters
> 
> badhouse + a more close range gamemode, not sure, need stairs behavior bc stairs too hard to get up/down  right now bc the slope angle is liek all surfaces are slopes
> 
> rocket elague is liek RL arena + vehicle free play
> 
> sandbox is like xxity + sandbox mode, 1 npc spawned, all waepons enabeld, no time limit


## Agent suggestion

### 2026-12-06T23:41:36.138Z — jason-mode-spec

Reuse the existing server-preset owner instead of inventing a second preset format, and resolve the proposed card identities against canonical config. Evidence (read-only, 2026-12-06): config/server-presets.json + src/network/server-presets.cpp already define id -> {server_name, map, mode, startup_npcs, npc_count, max_players, map_rotation, join_host}; the server consumes them and NPC count comes from --npcs N (src/network/net_mode.cpp:63) / server.startup_npc_count (src/gui/gui-main.cpp:274). Canonical ids from config/onlinemodes.json: funcounterstrike, team_deathmatch, survive_disasters, vehicle_arena, vehicle_freeplay, sandbox, infinite_xxity. Map evidence: dust2cyberiav4 (config/maps + already the canonical map in config/gamemodes/funcounterstrike.json), funworld3 (config/maps + already canonical in config/gamemodes/survive_disasters.json), badhouse (assets/maps/badhouse.glb, listed in config/gamemode-good-maps.json), tdmtest3 (assets/maps/tdmtest3.glb only; no config/maps entry, so runtime selectability is unverified), rl_arena (config/maps/rl_arena.json). Concrete mismatches to decide: funcounterstrike_1 and counterstrike_1 server presets currently set startup_npcs:false/npc_count:0, so an NPC-enabled Fun CS card needs an explicit preset variant; sandbox_1 currently runs funworld3 with 1 NPC, while the user describes sandbox as xxity-based. Also note funcounterstrike team entries set npcs:false in config/gamemodes/funcounterstrike.json, so --npcs and team npcs:false must be reconciled and proven, not assumed. Suggested minimal card schema: {id, title, description, thumbnail, server_preset_id (or inline mode/map/npc_count), optional rule overrides, order, play_label}. Thumbnail source is undecided (live capture vs authored image). Keep the 'more aggressive NPCs' wish on issue-0a2a3fc00768 rather than duplicating it here.
