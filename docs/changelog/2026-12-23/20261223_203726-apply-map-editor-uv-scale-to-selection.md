# Apply map editor UV scale to selection

- Session ID: session-af43e3aeaeac
- Owner: codex-texture-uv
- Issue: issue-d93503273953
- Status: source implemented, runtime pending

# Decision record

## Change: Bulk selection UV scale
- Problem and observed evidence: setSelectedChunkPartUvScale used only mSelection.front(); the material setter already iterates compatible selections. Context ctx-2127a8760fe2.
- Options considered:
  1. Edit each block separately - rejected because repeated manual edits take longer.
  2. Change only the primary block - rejected because it reproduces the reported behavior.
  3. Iterate the existing selection setter - chosen.
- Why this option: Reuses the existing selection, undo and render owners.
- Falsifiable check: Select two blocks, apply selection_uv 2 3, and observe a surface.applied event for each changed ID. Unselected blocks retain their values and undo restores prior scales and face overrides.
- Rollback: Revert only the UV setter and selection_uv command changes, preserving other edits in shared files.
- Spec: docs/specs/entity-editor/entity-editor.md, R-MAP-EDITOR-TEXTURE-01.

# Changes

- src/mapeditor/map-editor.cpp applies UV scale to every selected block and chunk part, clears face UV overrides, records one undo step and refreshes affected visuals.
- src/mapeditor/map-editor-commands.cpp exposes mapeditor selection_uv <u> <v>.
- Texture selection already uses the existing multi-selection material setter.

# Verification

- git diff --check passed for the touched files.
- Build and runtime verification remain pending. Request build-request-15ff7b990577 was not approved because shared build build-request-cf26068adf19 is still marked building. No competing build was started.
- The observed shared attempt game-dll-20261223T201749908876Z-109854 last recorded link.lld_linker.started at 20:25:08Z. No terminal summary was observed. The owner was notified.

# Changed files and reverse steps

| File | Change | Reverse |
|---|---|---|
| `src/mapeditor/map-editor.cpp` | Bulk UV setter | Revert only the UV function changes |
| `src/mapeditor/map-editor-commands.cpp` | Selection UV command | Remove only the selection_uv handler and help entry |
| `docs/specs/entity-editor/entity-editor.md` | Selection UV contract | Remove the added UV decision and contract |
