# Handoff: Lua-authored NPC Random Weapon TDM

Issue: `issue-2b0780a4d20c`
Primary user context: `ctx-e4d3df58a0f8`
Behavior contract: `docs/specs/gamemodes/npc-random-weapon-tdm.md`
State: issue is `plan_ready`; implementation is not started or runtime-proven.

## User intent

Add a TDM-like entry to the canonical gamemode list. NPCs choose a random
weapon and each NPC gets an independent random 1–999 simulation-tick hold
duration. The mode-specific choice/timing policy belongs in Luau. The user
explicitly separated melee redesign; that remains under
`issue-b3d7a9a0efb8`.

## Verified repository findings

- `config/luau/capabilities.json` declares server `world.find_actors`,
  `npc.set_loadout`, and `npc.set_behavior`.
- `src/luau/luau-script-host.cpp` implements `api_npc_set_loadout` by calling
  `npcApplyLoadout`.
- `src/npc/npc-spawn.cpp:npcApplyLoadout` clears `npc.body.weaponRuntimes` and
  reinitializes the loadout. Do not use it at each rotation unless preserving
  ammo/reload state is separately proven.
- `src/npc/npc-spawn.cpp:npcSwitchWeapon` already changes the equipped weapon
  through the NPC owner. Evaluate it for a reviewed equip-only capability that
  validates membership in the resolved loadout and preserves runtime state.
- `docs/specs/mods/luau-scripting.md` v1 supports world-project scripts with
  `-- @bind` selectors and `on_tick`; server Luau phase callbacks run in the
  fixed-tick loop. `config/luau/capabilities.json` also declares
  `game.on_round_phase`.
- The inspected gamemode JSON/masterlist schema has no mode-to-script binding
  declared in the current `config/luau/capabilities.json` or the Luau API
  reference. Verify all consumers before deciding the generic binding shape;
  do not create a mode-ID-specific C++ branch.
- Current working tree already had edits in `config/luau/capabilities.json`,
  `config/luau/mimita-api.luau`, `src/luau/luau-script-host.cpp`,
  `config/gamemodes/tdm.json`, and
  `docs/architecture/naming/canonical-names.md`. Check coordinator ownership
  and signal the likely owner before editing overlapping files.

Searches used:

```text
rg -n "world.find_actors|npc.set_loadout|game.on_round_phase|-- @bind|world project.*script|mode.*luau|script.*gamemode" docs/specs docs/issues config/world-projects src/luau
rg -n "npcSwitchWeapon|npcApplyLoadout|weaponRuntimes.clear|equippedWeaponId" src/npc src/luau/luau-script-host.cpp
rg -n 'npc\.equip|weapon\.list|weapon.*available|mode.*script|script.*mode' config/luau/capabilities.json src/luau docs/specs/mods/luau-scripting.md docs/specs/gamemodes
```

A gamemode JSON catalog search also used `rg -n --glob '*.json' '"(script|script_id|script_package|luau_project|world_project)"|modeScript|luau' config/gamemodes/masterlist config/gamemodes` and returned no matches. These searches confirm the APIs listed above and no exact declared
`npc.equip_weapon`, legal-weapon enumeration, or mode-to-script entry in the
searched declarations. The NPC behavior spec owner was notified of the scoped Lua policy edit in this activation and can merge it with broader policy work. Coordinate before editing that file again. Inspect every consumer and current branches again
before claiming a system capability is absent.

## Implementation sequence

1. Re-read `docs/specs/gamemodes/npc-random-weapon-tdm.md`,
   `docs/specs/npc-behavior/npc-behavior.md`,
   `docs/specs/mods/luau-scripting.md`,
   `docs/specs/dev-loop/agent-lanes-build-authority.md`,
   `docs/specs/dev-loop/change-to-evidence-latency.md`, and
   `docs/specs/dev-loop/agent-coordination.md`.
2. Establish the generic masterlist-to-Luau-script identity/binding and its
   validation, revision pinning, activation, failure, and reload behavior.
   Prefer an existing mode/project mechanism if the complete code search finds
   one.
3. Add/reuse reviewed capabilities for legal weapon IDs of an NPC and
   equip-only selection via `npcSwitchWeapon`. Do not reset weapon runtimes.
   Add bounded, causal proof events and negative controls through the existing
   logging/capability owners.
4. Provide deterministic independent per-NPC selection state. Choose one legal
   weapon plus an independent integer duration in `[1,999]`; count the
   authoritative fixed ticks; do not reselect until due; clear stale state on
   actor generation/removal. Do not consume combat aim/movement RNG.
5. Register the mode in canonical names and `config/gamemodes/masterlist`,
   using the shared TDM lifecycle and preserving the human TDM loadout. Generate
   any derived schema/API docs with their canonical generators.
6. Add the Luau mode script and scenario coverage. Keep all weapon execution in
   the existing NPC combat owner.
7. Before saving any compiler input, queue a DLL change note and a durable
   approved build request. Build only through the root dev-loop. Use a pinned
   live TDM mode run to prove at least three NPC schedules and actual equip
   events; test a fixed-timer/fixed-weapon mutation and prove the assertion
   fails. Keep build, runtime, and human feel review claims separate.
8. Read `game-generation.ready.postmortem`, append proof to the issue, update
   specs/changelog, and leave melee redesign separate.

## Evidence still missing

- No new mode registration, Lua script activation, equip switch, or runtime
  selection has been implemented.
- No pinned run, generation, journal, tick-rate sample, three-NPC schedule,
  mutation result, build, or gameplay acceptance exists for this mode.
- The complete legal weapon catalog and which definitions are valid for every
  NPC role/mode still need owner-backed verification.
- No claim is made that all NPC decision behavior has migrated to Luau.
