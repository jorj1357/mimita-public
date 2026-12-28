# RPG2012 region spawn proof

## Changes

- Added a visible isolated playtest in `devscripts/scenarios/rpg2012_region_spawn_v1.json`.
- Updated the local RPG2012 spawner and matching visible box to the floor level. Added bounded Luau entry, exit, and first-tick diagnostics.
- Preserved backups of the world files and wrote the matching content-addressed script blob.

## Evidence

Run `20261228_003835` passed all 8 scenario assertions on game generation 1672. The client journal records player entry at tick 376, five goblin spawns at ticks 376, 556, 736, 916, and 1096, and player exit at tick 1464. Earlier runs exposed a missing script blob, an unsorted capability list, and a trigger above the walkable floor.

Journal and result are under `logs/2026-12-28/20261228_003835/`. The scenario covers entry, repeated spawning, exit, and absence of script failures. Respawn after a kill and multiplayer occupancy remain untested.

## Decision record

Problem and evidence: A visible editor box and a saved script did not establish that the player remained inside the runtime trigger. Earlier playtests recorded zero or too few spawns.

Alternatives considered

- Inspect the saved script alone, rejected because it misses runtime loading and position errors.
- Add a separate synthetic spawn test, rejected because it would bypass the authored world.

Chosen option: Exercise the saved project through local play and assert the existing Luau events.

Why this option: It covers the same script and trigger used by the creator.

Falsifiable check: The scenario fails if fewer than three matching spawn events occur or the script fails to load.

Behavior contract: [Luau world scripting](../../specs/mods/luau-scripting.md).
