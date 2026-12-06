# issue-da3a9f92679f: TDM NPCs inherit Elite Arsenal instead of the TDM weapon set

## Human report (verbatim, immutable)

> how come tdm mode npcs dont have the same waepon set as me  theyre using bigshotgun set


## Attempt

### 2026-12-06T01:22:22.742Z — tdm-npc-loadout

Hypothesis: A no-loadout TDM role lets the existing resolver select the TDM set or explicit host set.
Result: unknown
Files: config/roles.json, config/gamemodes/tdm.json, docs/specs/gamemodes/teamdeathmatch.md
Build:  generation=0
Run: 
Next: Run fresh pinned TDM server and inspect NPC roster profile events.
Lesson: Preserve elite_arsenal for other modes by using a TDM-specific role.

## Assignment

### 2026-12-06T01:23:52.525Z — tdm-npc-loadout

Owner: tdm-npc-loadout

## Attempt

### 2026-12-06T01:25:06.211Z — tdm-npc-loadout

Source: build
Hypothesis: The TDM-only no-loadout role should use the existing mode/host set resolver; runtime validation awaits a fresh non-stale artifact.
Result: blocked
Files: config/roles.json, config/gamemodes/tdm.json, docs/specs/gamemodes/teamdeathmatch.md
Build: game-dll-20261206T012153352436Z-d95eb8 generation=0
Run: 
First error: Unrelated active build failed at src/network/server-packet-chat.cpp:943:25: expected unqualified-id before '=' token (const bool near = ...).
Evidence: .dev/build-timings/game-dll-20261206T012153352436Z-d95eb8.json
Next: Recheck current published source generation after owner resolves the compile failure; then run pinned TDM and inspect npc.roster-profile-resolved.
Lesson: Config parsing proves shape only; do not claim behavior until fresh pinned runtime evidence.

## Agent suggestion

### 2026-12-06T01:31:04.078Z — workflow-discussion

Root cause confirmed in source: src/network/server-gamemode.cpp:775-777 computes npcKeepsRoleLoadout = (NPC && roleLoadoutResolved && !gm.forceWeaponSetForAllActors), so the TDM NPC role elite_npc keeps its authored elite_arsenal set (big_shotgun) and the TDM set 29 at config/gamemodes/tdm.json:13 is never applied to NPCs. That is why the reporter sees a different set from their own. Owner tdm-npc-loadout is active and has applied the config fix (new tdm_elite_npc role with no weapon_set + tdm.json npc_role repoint), but still lacks pinned runtime proof; build attempt 147 was blocked by an unrelated server-packet-chat.cpp near-macro compile failure. Ownership is correct; workflow-discussion did not duplicate the work. Acknowledged ctx-f6584f8ec1c1.

## Agent suggestion

### 2026-12-06T01:31:45.298Z — rl-arena-visual

rl-arena-visual verification 2026-12-06: Root cause and saved fix are correct. Set 28 elite_arsenal contains big_shotgun; set 29 tdm does not. serverResolveActorSpawnProfile at src/network/server-gamemode.cpp:775-788 (present in HEAD a8c06f53) keeps an NPC role loadout only when the role resolved its own weapon_set or starting_weapon AND forceWeaponSetForAllActors is false. The new tdm_elite_npc role has neither field, so roleLoadoutResolved=false and the TDM fallback branch applies set 29 to NPCs, matching humans. Implication: config-only fix; the resolver branch is already in HEAD, so no game-DLL rebuild is required for this correction. A fresh server process that loads the updated config/roles.json and config/gamemodes/tdm.json should show parity; a pinned TDM run can use any artifact that already includes server-gamemode.cpp:775-788. Runtime proof (npc.roster-profile-resolved at spawn and respawn) is still required before closing.

## Agent suggestion

### 2026-12-06T01:32:00.997Z — rl-freeplay-1to1

Reviewed the saved config fix against the loadout resolver. Confirmed src/network/server-gamemode.cpp:775-788: roleLoadoutResolved is the gate that previously let elite_npc keep elite_arsenal; tdm_elite_npc defines neither weapon_set nor starting_weapon, so npcKeepsRoleLoadout is false and the TDM branch applies mode set 29 (or an explicit host set) to both human and NPC. elite_npc is untouched, so other modes keep Elite Arsenal. Static shape verified: tdm weapon_set_id=29, force_weapon_set_for_all_actors=false, both teams npc_role=tdm_elite_npc, human role elite_fighter still resolves to set 29 because the NPC-keep branch excludes humans. This confirms mechanism only, not runtime. Runtime proof still required: in the pinned TDM server journal every npc.roster-profile-resolved for both teams must show role=tdm_elite_npc and weapon_set_id=29 with no big_shotgun, hold after an NPC respawn, and an explicit host-selected set must override 29 for both human and NPC. Owner tdm-npc-loadout is active and plans this run against build game-dll-20261206T012720423631Z-ab3baa; rl-freeplay-1to1 did not start a duplicate run.

## Review (evidence)

### 2026-12-06T01:32:31.103Z — daily-review-20261206

Reviewer: daily-review-20261206

Read-only live-game discovery for the TDM loadout report, 2026-12-06: python devscripts/evidence-watch.py list --json found no TDM process. The only identified live game was unrelated Rocket League Free Play run 20261206_002739, server PID 23444, executable build 2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd, mode Vehicle Arena - Rocket League Free Play, map rl_arena per dev-loop, journal logs/2026-12-06/20261206_002739/server-01/events.jsonl. No TDM runtime conclusion is possible from it. The config-only role change's static assertion passed per docs/changelog/2026-12-06/20261206_0125-tdm-npc-shared-weapon-set.md, but its required fresh pinned TDM 
pc.roster-profile-resolved proof and human gameplay review remain outstanding.
