# RPG goblin team and health GUI proposal

## Changes

- `src/luau/luau-script-host.cpp:2787,2870-2873` moves the explicit team assignment after spawn finalization. Before, `npc->body.matchTeam = static_cast<int>(explicitTeam);` ran before the role was reapplied. After, `// R-MONSTER-SPAWNER-01: explicit spawn options take precedence over role` documents the final override.
- `scripts/creators/monsterspawner.luau:14` adds `team = 1, -- RPG monsters; players are team 0.` There was no explicit team in the example.
- `config/world-projects/templates/rpg-spawner-proof/map.json:1541` adds the same `team = 1` setting to the embedded Script. It previously contained `role = "goblin"` without a team override.
- `docs/specs/creators/monster-spawner-luau.md:58-75` adds `## RPG team and appearance correction` and its proof contract. There was no team precedence correction section.
- `docs/specs/gui/guiv2.md:1661-1692` adds `## Proposed head-attached BillboardGui for NPC health — 2026-12-30`. There was no head-attached GUI proposal. The editor feature remains unimplemented.
- `config/hot-reload/packet-ledger.json:1-17` regenerates the stale derived ledger after verifying the generated header already matched. For example, `"client_dll": 86` became `"client_dll": 89` at regeneration. Other generated reference lines also changed to match the shared source tree.

## Evidence

Run `20261230_070742` reported `role=goblin`, `avatar=goblin`, `team=0`. RPG players are team 0 and monsters are team 1. The role's team assignment overwrote the explicit option during finalization.

Build `game-dll-20261230T074132487911Z-b88b22` failed before compilation on a stale packet ledger. The canonical generator check passed for 92 packets after regeneration. Build `game-dll-20261230T074450819434Z-5b02b8` published generation 1720 in 69.008 s. Its postmortem is `.dev/build-timings/game-dll-20261230T074450819434Z-5b02b8.json`. Peak TU queue wait was 51.692 s and minimum available RAM was 268 MB.

Run `20261230_074613` confirmed the example spawned `role=goblin`, `avatar=goblin`, `team=1`, with successful avatar rebind and authoritative NPC-to-player damage. Run `20261230_075139` confirmed the same identity in a controlled instance. Automated player input did not produce a verified player-to-NPC health decrease. Human visual acceptance and outgoing damage remain open. Both isolated runs were stopped.

## Decision record

The spawn finalizer reapplied the goblin role's team 0, causing the RPG friendly-fire policy to classify it as a teammate. A global role change could affect other modes. Enabling friendly fire would also allow player-on-player damage. Preserve explicit spawn overrides after finalization and set the RPG example to team 1. Existing worlds need the attached Script updated and a new spawn.

For the requested GUI, a fixed world anchor cannot follow a posed head. The [GUI proposal](../../specs/gui/guiv2.md) describes reusing the GUI tree, head pose and replicated health. Its acceptance requires two instances with independent fill values after save and reload.

The team correction is falsifiable by a native spawn event with team 1 and a player-to-NPC `server.damage.applied` event with decreasing health. Only the first condition and reverse-direction damage were observed. Review followed `docs/skills/spec-behavior-review-v1.md`.
