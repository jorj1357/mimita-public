# Creative RPG editor foundation: identity, placement, grouping, Luau healing and NPC dialogue

- Session ID: work-8950ab3d143f
- Owner: opencode-creative-rpg
- Status: partial milestone implemented; slices 1, 4, and 5 dialogue verified in pinned runtime; remaining slices open
- Issue: issue-565902eed8a7 (parent issue-7fa82d2dcce5)

# Decision record

## Change: Durable model grouping, placement fallback, script capability persistence

- Problem and observed evidence: The 3D editor created sequential block IDs, always placed parts 8 m ahead of the camera, had no durable Model/Folder grouping or Ctrl+G path, and in-game project script-save persisted an empty capability manifest even when the Luau source declared `@capabilities`, causing `luau.api.denied` and no healing.
- Options considered
  1. Add a separate grouping store and duplicate selection logic. Rejected; the map document already owns authored object data and MapEditor already owns selection.
  2. Store group membership in the existing map document by stable member references and resolve selection through MapEditor, and route script-save capability extraction through the existing Luau header parser. Chosen.
  3. Hardcode healing-pool coordinates in C++. Rejected; scripted interaction must remain creator-authored through the Luau service.
- Why this option: It preserves one authored-map owner, one selection owner, and one Luau header parser, and keeps existing maps loadable without migration.
- Falsifiable check: On generation 1386/1390, pinned editor scenarios must show placement events with fallback distance 10 m, durable model creation/primary/selection after reopen, persisted nonempty capabilities, authoritative damage, and 20 fixed-tick heals without denied/authority/crash events. Result: PASS.
- Rollback: Revert the map-config/group fields, MapEditor placement and grouping methods, script-save capability changes, and the new scenarios; existing map JSON without `object_groups` remains compatible.

# Specification alignment

- docs/specs/entity-editor/entity-editor.md: R-MAP-EDITOR-PART-PLACEMENT-01, R-MAP-EDITOR-SELECTION-01, R-MAP-EDITOR-EXPLORER-01 (partial).
- docs/specs/creator-tools/3d-editor-owner-decisions-2026-12-18.md: decisions 2, 3, 10.
- docs/specs/world-projects/world-projects.md and docs/specs/mods/luau-scripting.md: project script document and capability declaration ownership.
- docs/specs/gamemodes/rpg.md: fixed 60 Hz healing tick proof target; no change to the existing one-percent-per-tick rule.

# Implementation

- src/gamemode/map-config.h and src/gamemode/map-config.cpp: durable MapObjectGroup records, serialization/parsing, collision-resistant generated IDs across authored object kinds, group lookup/creation/pruning.
- src/mapeditor/map-editor.h and src/mapeditor/map-editor.cpp: ray-based placement with 10 m miss fallback, Ctrl+G grouping, PrimaryPart assignment, model/child selection, model selection persistence, delete cleanup, focused placement/group events.
- src/mapeditor/map-editor-commands.cpp: group, group_folder, primary, select_model, groups, and select_child command surfaces.
- src/mapeditor/map-editor-projects.cpp and src/luau/luau-script-host.{h,cpp}: escaped multi-line script-save input and shared declared-capability parsing persisted into the script manifest.
- devscripts/scenarios/rpg_creator_slice1_identity_grouping_v1.json, rpg_creator_slice4_healing_pool_v1.json, rpg_creator_slice5_npc_dialogue_v1.json, rpg_creator_restart_reopen_v1.json.
- docs/evidence/creative-rpg/slice4-healing-20261219_060628.md: persisted measurement report.

# Evidence

- Build build-request-d1752eb21b51 published generation 1386 (DLL SHA-256 9b20c78cbce6106cc9ae84fe9d22ecc9db4c4f83e440146637aba06316c4d734). Postmortem .dev/build-timings/game-dll-20261219T052123167756Z-017f5b.json: total 38.422s, link 9.094s, object scan 5.031s.
- Build build-request-005b6f7011f2 published generation 1387 (DLL SHA-256 7779cb7c653a4bceaa9e0d1da6e2cc0ccfb09c300ddc0cdd58053ab4e88095ac). Postmortem .dev/build-timings/game-dll-20261219T053051676019Z-17280d.json: total 247.875s, compile 211.328s; post-build verifier failed on unrelated vehicle.prediction.disabled launch probe.
- Run 20261219_052714 on generation 1386 PASS 10/10 assertions: create, placement, model grouping, PrimaryPart, model/child selection, save and same-process reopen. Proof task-proof-a7b39e91936f verified for rpg-slice1-editor-grouping-proof.
- Run 20261219_060628 on generation 1390 (DLL SHA-256 2cd8b4f9d6dbedce697619d04f35e1c1fb1b5ae7eb20c5ced2b6414c5978a4a9) PASS 8/8 assertions: in-game script save with persisted capabilities, playtest, damage 20 (health 80), 20 `luau.actor.heal` events at ticks 20-39 restoring health 81->100, no denied/authority/crash. Proof task-proof-c15bd4cf9fd8 verified for rpg-slice4-healing-tick-proof.
- Run 20261219_061029 on generation 1390 PASS 13/13 assertions: two unique NPC spawn IDs 100/101 with avatar `abusiveboy`, two interaction activations, two dialogue announcements, return and project reopen, no denied/authority/crash. Proof task-proof-42780e84b28a verified for rpg-slice5-npc-dialogue-proof.
- Run 20261219_060930 exposed a crash with two role=goblin NPCs after dialogue: `process.crash` ACCESS_VIOLATION; crash report logs/2026-12-19/20261219_060930/crashes/crash-2026-12-19_01-09-57-908.txt and minidump retained; filed as issue-3d8e64aefe02.
- Run 20261219_061221 opened the saved project and reloaded the persisted NPC script in a fresh process (actor IDs 100/101 spawned), but the client exited abruptly before the interact step with no process.crash event; fresh-process dialogue replay remains unproven.

# Remaining proof and unresolved gaps

- Full live two-client collaboration, continuous Play/Pause authoring, conflict resolution, author-scoped undo, reconnect convergence, pause-preserving chat/file transfer, and pause/rollback policy remain unproven; conflict window N, pause scope, permissions, and transient-state persistence still need owner decisions.
- Healing proof covers the fixed-tick scripted edit and in-game script-save path, not malformed reload error text, last-valid script preservation, memory quota, or infinite-loop quarantine; those remain on editor-tagged-healing-pool-luau.
- NPC proof covers dialogue, distinct IDs, stable avatar, save/reopen and native spawn path, but not an authored idle animation clip or template update modes; template migration policy remains open. Goblin NPC crash issue-3d8e64aefe02 remains open.
- Village building/grouping proof is same-process save/reopen only; cross-process restart proof and full Ctrl+G/Alt-click/reparent/undo UI acceptance remain open. Visual/human acceptance and full combined RPG reward/inventory/restart workflow are not claimed.
- Build postmortem suggestions recorded in issue-565902eed8a7: object-scan/link cost and shared-header compile fanout under concurrent load; keep follow-up edits batched and run isolated scenarios off active build slots.
