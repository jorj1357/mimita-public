# issue-e5c43cd079e3: Runtime-spawned NPCs are not admitted to the authoritative server NPC map

## Human report (verbatim, immutable)

> yes do that  do the current slice like the 1 nad 2 then if u can  do live authroign do that but just ensure we get the original thing done first


## Attempt

### 2026-12-13T00:33:02.213Z — survive-luau-loop

Source: build (build-request-8fe9b8dcd283:requested)
Hypothesis: Prove native Jason admission and Luau round-phase hook for the smallest Survive the Disasters loop
Result: unknown
Files: src/gamemode/disaster-primitives.cpp, src/luau/luau-script-host.cpp, src/luau/luau-script-host.h, src/network/server-gamemode.cpp, src/network/server-npcs.cpp, src/network/server-npc-admission.h, config/luau/capabilities.json, config/luau/mimita-api.luau, docs/specs/gamemodes/disaster-luau-packages.md
Build: build-request-8fe9b8dcd283 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-13T00:47:20.435Z — survive-luau-loop

Source: build (build-request-8747a56b9200:requested)
Hypothesis: Retry the proven-survive build after the canonical packet ledger regeneration
Result: unknown
Files: src/gamemode/disaster-primitives.cpp, src/luau/luau-script-host.cpp, src/luau/luau-script-host.h, src/network/server-gamemode.cpp, src/network/server-npcs.cpp, src/network/server-npc-admission.h, config/luau/capabilities.json, config/luau/mimita-api.luau, config/hot-reload/packet-ledger.json
Build: build-request-8747a56b9200 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-13T01:15:01.955Z — survive-luau-loop

Source: build (build-request-737a8a1c3c46:requested)
Hypothesis: Preserve runtime-owned NPC role identity so Jason attacks and the Luau disaster proof can complete
Result: unknown
Files: src/gamemode/disaster-primitives.cpp, src/luau/luau-script-host.cpp, src/network/server-npcs.cpp, src/network/server-npc-admission.h
Build: build-request-737a8a1c3c46 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-13T01:18:14.403Z — survive-luau-loop

Run 20261213_010452 (gen 1201) proved the admission path: server.npc.admitted for Luau actor 104 showed team 1, health 6666, avatar jason, and server.npc.lifecycle.trace showed snapshot_included=true. The actor moved from [121,90.98,325] to [141,91,312] to [159,82,312] to [231,22,312] (displacement > 0.5 m). Defect found: adoptNewServerNpcs overwrote the runtime role with the team_roster profile (team 0, health 100, random avatar, elite_squad), so Jason never attacked. Fix in progress: re-apply the authored role after finalize and skip mode roster adoption for runtime-owned NPC ids. Cleanup: luau.actor.remove actor 104 removed=true at round end.

## Agent suggestion

### 2026-12-13T01:31:40.632Z — survive-luau-loop

Final runtime proof 20261213_011859 (generation 1202): server.npc.admitted actor 101 team 1 health 6666 avatar jason; server.npc.lifecycle.trace snapshot_included=true; actor moved 121,90.98,325 -> 141,91,312 -> 159,82,312 -> 231,22,312; server.damage.applied attacker 102 (npc, team 1) -> target_actor_id 1 (player), source rocket_explosion, 126 damage, killed:true; kill.reward killer 102 victim 1 weapon rocket_launcher. Actor 101 killed five bots in round 92. Client client.npc.avatar.bind actor 101 avatar jason. Cleanup luau.actor.remove 101/104 removed:true; no orphan event. Evidence: docs/evidence/20261213-survive-luau-loop.md. Gate 2 human play still open.
