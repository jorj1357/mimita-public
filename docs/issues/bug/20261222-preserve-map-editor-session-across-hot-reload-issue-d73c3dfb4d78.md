# issue-d73c3dfb4d78: Preserve Map Editor session across hot reload

## Human report (verbatim, immutable)

> When you hot reload, if you're in the map editor, then it like, it resets the whole state.


## Agent suggestion

### 2026-12-22T18:15:47.508Z — rpg_creator

Source: MapEditor::reload at src/mapeditor/map-editor.cpp:8872 clears selection and undo on successful map JSON reload; this does not establish the native hot-reload failure. projectExplorerRows at :124 returns empty when currentWorldProjectId() is empty. Trace native activation and project identity before changing restoration.

## User context

### 2026-12-22T19:27:20.974Z — opencode

<!-- user-context:ctx-55abb7d115a7 -->
Context: `ctx-55abb7d115a7`
Source reference: `ses_d60c70b2bffea47DzJnppjwkuw:msg_29f38f5b300147SSGwqc43cDe1`

```text
You are a subagent spawned by another session.
Read-only investigation in C:\mimita-v9. Do not edit files or start processes. Task: finish Slice 2 (issue-d73c3dfb4d78) preserve Map Editor session across hot reload/game-generation swap. Inspect existing implementation and exact owners: MapEditor singleton state in src/mapeditor/map-editor.h/.cpp, map-editor-module state export/import (src/mapeditor/map-editor-module.cpp), resident state slots (src/game/resident-state-module.*, src/host/abi/game-host-abi.h, config/hot-reload/state-schema.json, src/host/host-runtime.cpp), project recovery in map-editor-projects.cpp, hot reload activation paths. Identify what state is lost on game DLL reload vs module reload, existing mechanisms for migrating host/game state, constraints (ABI/state schema/codegen), and the smallest safe implementation to preserve project identity, unsaved map draft/config revision, selection, camera, explorer expansion/search, undo where safe, animation draft, with bad-state rejection/rollback. Return concise findings with exact file paths, function names, line ranges, and ordered implementation steps. No source edits.
```

## Agent suggestion

### 2026-12-22T21:18:52.184Z — rpg-creative-cont

Failed hot-reload rollback proof on gen1505 run 20261222_204704 (PID 5860, stopped cleanly): project slice2_rollback_probe block rollback_block [12,34,5] revision7 undo_depth2 selection1; private ready manifest missing DLL candidate generation1506 produced game.generation.activate-failed candidate missing + game.generation.rollback reason candidate_missing last_known_good_generation1505 with no game.generation.activated; same PID preserved block/selection/revision/undo and saved map.json; malformed ready manifest produced game.generation.ready-invalid parse error with state preserved; state.migration.selftest emitted migrated=true rejected=true old_state_preserved=true. Minor noted observation: malformed ready file repeats ready-invalid each poll (potential log noise, no source change).
