# NPC Luau decision ownership map

- Date/time: `2026-12-14T17:32:51Z` (UTC)
- Issue: `issue-b3d7a9a0efb8`
- Scope: documentation/spec and issue-tracker mapping only

## Decision record

- Problem and evidence: The NPC behavior spec already states Luau owns policy,
  but its movement-technique section still said C++ selects and sequences
  techniques. The tuning inventory said logic stays in C++, pointed values
  toward JSON and retained an old C++ phase-gate checklist; the movement
  architecture said decision logic lives in C++. Source search found active
  native policy surfaces in `npc-behavior-module.cpp`, `npc.cpp`,
  `npc-combat.cpp`, `npc-utility.cpp`, `npc-navigator.cpp`, `npc-targeting.cpp`,
  `npc-state-machine.cpp`, `npc-traversal.cpp`, `npc-perception.cpp`,
  `team-brain.cpp`, `npc-spawn.cpp`, `server-npcs.cpp`, and
  `server-gamemode.cpp`. Luau's registered NPC controls in
  `luau-script-host.cpp` include `set_behavior`, `set_loadout`, `request_goal`,
  and `clear_goal`; that is not the complete live policy/action API.
- Options considered:
  1. Leave the existing spec as-is and append only a tracker comment — rejected
     because the normative documents would still assign decisions to C++.
  2. Move behavior execution into C++ first and expose selected numeric tuning —
     rejected because it preserves the relink barrier the user wants to remove.
  3. Align the spec, tuning ledger, and movement architecture on Luau-owned
     policy and behavior data; record current native policy as migration debt
     and retain native execution/physics authority — chosen.
- Why chosen: This establishes one consistent destination for every NPC type
  and mode while preserving the engine's authoritative physics, actor lifecycle,
  collision, weapon legality, damage, networking and presentation.
- Falsifiable check: A future NPC policy edit must be possible by hot-reloading
  Luau without C++ relink or actor respawn, and the run journal must causally
  join script revision, decision ID/reason, requested action, validated native
  action and visible outcome. A native role/mode/archetype decision branch or
  missing causal link falsifies completion.
- Durable decision reference: `docs/specs/npc-behavior/npc-behavior.md`,
  Decision log, 2026-12-14; issue `issue-b3d7a9a0efb8`.

## Files changed

| Path | Change |
|---|---|
| `docs/specs/npc-behavior/npc-behavior.md` | Added the decision-domain/source ownership map, native provider entry points, Luau API gap, stable path-agnostic preset IDs, migration rule, and decision log; corrected legacy C++ movement technique statements and marked JSON tuning as migration reference. |
| `docs/specs/npc-behavior/npc-tuning-inventory.md` | Reframed the tuning inventory as a migration ledger, set Luau as behavior-value owner, and marked old JSON phase-gate criteria as superseded. |
| `docs/architecture/player-npc-systems/npc-movement.md` | Removed the C++-owned decision rule and aligned movement/navigation policy with the Luau target. |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` | Added the verbatim user request and a source-trace discussion entry with migration domains, current Luau API gap, event causality gap, and cross-links to FCS/Payload/navigation/cart issues. |
| `docs/changelog/2026-12-14/20261214_173251-npc-luau-decision-ownership-map.md` | This session record. |

## Evidence and validation

- Repository-wide source search covered `src/npc`,
  `src/network/server-npcs.cpp`, `src/network/server-gamemode.cpp`, and
  `src/luau/luau-script-host.cpp`; reviewed native policy functions in the
  behavior provider, utility, team brain, navigator, combat, perception,
  traversal, spawn, and actor update owners.
- Checked for contradictory normative phrases (`C++ movement technique
  repertoire`, `C++ procedure`, `Logic stays in C++`, and `Decision logic lives
  in C++`) in the three updated policy documents; none remain.
- The source-to-Luau mapping is a design inventory, not implementation proof.
- Behavior values, skill tiers and technique parameters target Luau-authored
  modules/data; shared physical movement and collision configuration remains
  native mechanics.
  No C++/Luau runtime behavior changed; no build, gameplay run, replay, or human
  Gate 2 acceptance was performed.
- Gate 1 runtime proof remains open in `issue-b3d7a9a0efb8`. Existing related
  issues remain independently tracked: `issue-be1adb51b6ac` (FCS),
  `issue-676d43d88c5a` (Payload NPC behavior), `issue-a2f28921218c` (navigation),
  and `issue-87d8c9c7ffb1` (cart collision).
