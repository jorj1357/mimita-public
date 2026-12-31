# Luau GUI implementation handoff

## Task

Extend `issue-abf78ac324d9` with a cold-start handoff for the Community browser and the game-wide Luau GUI migration. User context `ctx-04aa523ba4f4`.

## Decision record

- Problem and evidence. The existing GUI issue describes the migration, while the Community screen still uses `drawOnlineMenu`, JSON layout and native browser rows.
- Rejected alternative. A separate GUI issue would split ownership of the same migration.
- Chosen option. Append the browser proof and migration sequence to the existing issue. Follow the Luau authoring direction in [GUI architecture](../../specs/gui/guiv2.md).
- Falsifiable check. A fresh agent can find the entry points, implement the browser with live Luau edits, and show rendered and action evidence before expanding to other screens.

## Evidence

The issue contains source paths, acceptance checks and the dev-loop proof workflow. No gameplay or native code changed. Runtime verification remains for the implementation agent.
