# Map editor texture selection and spawn toggles

## Changes

- Apply the chosen material to every selected block or chunk part in one undo step. Clear face overrides for whole-object assignment.
- Expose Enabled for authored entities and chunk spawns. Keep disabled entities in the outliner.
- Add selection_material and selection_enabled commands using the same editor setters.

## Source

| Path | Purpose |
|---|---|
| `src/mapeditor/map-editor.cpp` | Selection setters and inspector |
| `src/mapeditor/map-editor.h` | Enabled setter declaration |
| `src/mapeditor/map-editor-commands.cpp` | Live selection commands |
| `docs/specs/entity-editor/entity-editor.md` | Behavior decisions |

# Decision record

- Problem and observed evidence: the material setter used only mSelection.front(); the inspector lacked an enabled control for entities and chunk spawns.
- Options considered: applying the picker independently to each object was rejected because repeated geometry rebuilds would split undo. A separate spawn availability setting was rejected because existing authored objects already store enabled.
- Chosen: reuse the existing material and enabled fields and shared selection setters. Decisions are recorded under R-MAP-EDITOR-TEXTURE-01 and R-MAP-EDITOR-SPAWN-01 in the map editor spec.
- Why this option: it keeps a single authored state and supports one undo operation for a selection.
- Falsifiable check: two selected blocks must receive the same material, and disabling then enabling a spawn must change its persisted enabled flag.

## Evidence

Generation 1447 published successfully. Build attempt game-dll-20261221T210654386708Z-8c44e5 took 45.921 s, compiling 2 sources and skipping 789. Earlier generation 1446 took 234.921 s with 19 compiled and 17 header fanout.

Live isolated run 20261221_211348 recorded wood on proof_a and proof_b and enabled false then true on spawn_b. Saved version 998c108809962a0f5b3eb4b587a208f00e58edeff2e0280111a289ef3132ef59 preserved spawn_a enabled and spawn_b disabled. See docs/evidence/map-editor/20261221-texture-spawn-selection.json.

The command path exercised the shared setters. Visual picker/inspector interaction and actual server respawn selection remain unverified. The initial test launch failed its active-mode check; subsequent isolated run completed and stopped.
