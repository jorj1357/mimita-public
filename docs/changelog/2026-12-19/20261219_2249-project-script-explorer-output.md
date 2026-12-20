# Project script explorer and output

- Session ID: work-5f8fa903e71e
- Owner: codex-project-script-explorer
- Issue: issue-565902eed8a7
- Status: compiled and runtime workflow partially verified, visual interaction review pending

# Decision record

## R-CODE-EXPLORER-OUTPUT-01

- Problem and evidence: the screenshot reports an attempt to index nil with interaction. The scratchpad executes a standalone VM without the world API. Project script execution belongs to the authoritative world runtime. Default world logging also filters verbose log.info output.
- Options considered
  1. Grant world APIs to the scratchpad. Rejected because standalone execution would bypass the project runtime and its authority boundary.
  2. Add a separate output file and project format. Rejected because existing journal and world-project store already own these data.
  3. Extend the existing outliner, script transaction and journal view. Chosen because it retains the existing project identity and save conflict handling.
- Why this option: it preserves the project transaction and uses the host journal path when the DLL has no local path. Buttons convert screen coordinates back to design coordinates before drawing and handling input.
- Falsifiable check: create a script under ServerScriptService, double-click it, save with Ctrl+S, start Play Test, and observe script output and the journal path. Save invalid source and verify the last valid revision remains active. Return to the editor, save the project and reopen it.

# Changes

- Added a project tree view in the map outliner and an Add Script context action on ServerScriptService.
- Connected project document Ctrl+S to the existing script transaction, including declared capabilities.
- Added a bounded output pane backed by existing events.jsonl journals. Made log.info visible at the default world logging level.
- Kept the script document available during Play Test for live saves. Scratchpad execution remains isolated.
- The displayed .mproj root is a view of the active world project. No new package format was introduced.

# Changed files

| File | Purpose |
| --- | --- |
| `src/mapeditor/map-editor.cpp` | Project script workflow |
| `src/mapeditor/map-editor-projects.cpp` | Project script workflow |
| `src/mapeditor/map-editor-projects.h` | Project script workflow |
| `src/luau/luau-code-editor.cpp` | Project script workflow |
| `src/luau/luau-script-host.cpp` | Project script workflow |
| `src/game/game-input-module.cpp` | Project script workflow |
| `config/gui/code-editor.json` | Project script workflow |
| `docs/specs/creator-tools/code-editor.md` | Project script workflow |

# Verification

- Scoped git diff --check, GUI JSON parsing, packet registry check, and changelog validation passed.
- Build request build-request-e42f034db11b published generation 1408. Its postmortem recorded 525.188 s total and 443.5 s compile time. The largest TUs were luau-script-host.cpp and map-editor.cpp. The worker suggested reducing TU fanout and competing work. Final journal-path and button-coordinate fixes were saved after that snapshot.
- Follow-up request build-request-67bff50095c5 published generation 1409, SHA-256 d40b5a53508c9ad95c7fa3ddf858e9805c08ff1c3c6eb905dbc450f5b47a023d. Postmortem .dev/build-timings/game-dll-20261219T230152845642Z-25183c.json recorded 92.546 s total, including 56.109 s source preflight, 1.953 s compile and 6.734 s link.
- Run 20261219_230354 opened the project script, rendered the editor and outliner, started Play Test and registered interaction.add. A malformed save produced a compile rejection at line 3 column 11 with the prior active hash. Repair loaded and printed the new message. Return, project save and script reopen were journaled.
- Run 20261219_230953 reopened the project and recorded interaction.add, interaction.activate with tag door, and the script's Door activated message. Proof task-proof-4fb779af779f verified the activation event.
- Journals are under logs/2026-12-19/20261219_230354/client-01/events.jsonl and logs/2026-12-19/20261219_230953/client-01/events.jsonl. Both isolated runs were stopped. The test project codex_editor_230354 remains in the local project store.
- The isolated game window was embedded in the dashboard and could not be uniquely targeted for physical clicks. Double-click, context-menu selection, Ctrl+S and visual layout still need direct UI acceptance. The runtime commands exercised the underlying project and Play Test paths.
