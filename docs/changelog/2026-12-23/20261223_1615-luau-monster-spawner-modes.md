# Luau monster spawner modes

Added `scripts/creators/monsterspawner.luau` and the R-MONSTER-SPAWNER-01 specification. The script supports player proximity and population maintenance, with a default replacement delay of 60 server ticks. Monster definitions select existing roles or NPC templates and can override supported spawn fields in Luau.

The saved rpg2012 script remains unchanged. Its original proximity behavior and reward-zone association were inspected. The live editor was visible, but interaction was interrupted by detected user input. The project lives outside the writable repository workspace. No live runtime proof was obtained for the new script.

## Decision record

- Problem and evidence: the saved script spawns one goblin once on player entry. It cannot maintain a population or expose reusable monster definitions.
- Considered options: native spawning requires a build and moves policy out of the script. Duplicating the reward system would create a second owner.
- Chosen option: compose existing Luau spawn, state and trigger APIs. Keep rewards with the existing zone owner.
- Falsifiable check: with population count 1 and delay 60, kill the owned NPC and verify the next spawn occurs at least 60 server ticks later, even with no nearby player. Proximity mode must not spawn before player entry.
