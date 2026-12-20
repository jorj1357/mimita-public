# Creative Platform 3D RPG implementation handoff

## Assignment

Implement and verify the 3D creator-to-playable-RPG milestone in the existing
checkout. Creative Platform is the parent (issue-7fa82d2dcce5). Use
issue-565902eed8a7 as the end-to-end integration owner and
issue-848a5ba01470 for editor feature slices. Reuse the shared C01–C13
workstreams through their existing owners and dependencies. This milestone does
not complete the entire Creative Platform.

Read AGENTS.md, docs/ROUTER.md, the creative-platform architecture, entity
editor and world-project specs, the owner decisions in
docs/specs/creator-tools/3d-editor-owner-decisions-2026-12-18.md, and
docs/audits/2026-12-18-3d-editor/3d-editor-implementation-roadmap.md.
Use the audit feature matrix for source references and the existing rules for
requirements. Inspect the current checkout and issue state before editing.

## Execution sequence

1. **Reconcile decisions and proof.** Map the existing tasks on
   issue-565902eed8a7 and issue-421c5be1669f to the phases below. Reuse
   existing tasks where possible. For each uncovered behavior, link a task
   with a rule ID, owner function, dependency, positive and negative
   assertions and required run evidence. Resolve only the decisions needed
   for the next slice. Record decisions in the owning spec before multi-owner
   changes. Ask the owner about material unresolved choices.
2. **Project lifecycle and identity.** Trace Create/My Creations through
   src/gui/gui-main.cpp, src/mapeditor/map-editor-projects.cpp,
   src/project/project-catalog.cpp and src/worldproject/world-project-store.cpp.
   Establish the agreed project envelope and stable object IDs using C01.
   Preserve existing project data and migrate explicitly. Verify create,
   save, restart and reopen with unchanged IDs and asset references.
3. **Basic editing.** Work in src/mapeditor/map-editor.cpp,
   src/mapeditor/map-editor-module.cpp and src/game/game-input-module.cpp.
   Rules R-MAP-EDITOR-PART-PLACEMENT-01, R-MAP-EDITOR-SELECTION-01 and
   R-MAP-EDITOR-GIZMO-01 govern placement, selection and transforms.
   Trace both input routes. Add the agreed 10 m no-hit fallback, Ctrl+G
   Model, PrimaryPart and Folder selection semantics through the shared
   graph. Preserve world transforms when that reparent option is selected.
   Verify visible handles, cancel, single-gesture undo/redo and reopen.
4. **Inspector and appearance.** Use R-MAP-EDITOR-EXPLORER-01,
   src/gamemode/map-config.h and src/map/map-authored-geometry.cpp with
   the shared property schema. Verify multi-selection, invalid values,
   six face overrides, UV and independent opacity through rendering and
   collision where applicable. Reject invalid values without mutation.
5. **Scripted interaction.** Reuse src/luau/luau-script-host.cpp and
   the creative capability registry. Author a tagged healing pool through
   the editor and script service, with bounded script execution and precise
   reload errors. Verify healing against the chosen tick cadence and
   preserve the last valid script on rejected reload where specified.
6. **NPC and animation.** Reuse actor preset, animation and
   src/entities/player-avatar-animations.cpp owners with
   src/creative/creative-time.h and creative-timeline.h. Verify two
   independently identified NPC instances, dialogue and an authored idle
   animation after save/reopen. Test both template update modes once
   state migration policy is agreed.
7. **Live world and collaboration.** R-MAP-EDITOR-SIM-01 governs the
   continuous world. Reuse src/worldproject/world-edit-session.cpp,
   src/network/server-gamemode.cpp and the C10–C13 owners. Author edits
   while playing and paused; preserve chat/file transfer while simulation
   is paused. Verify authorized commits, rejection without mutation,
   competing edits, author-scoped undo, reconnect and convergent revisions
   with two clients. Resolve conflict-window and pause/rollback policy
   before implementing those semantics.
8. **RPG integration.** Route through docs/specs/gamemodes/rpg.md and
   docs/specs/data-saving/rpg-world-profile-sync.md. Verify a player can
   interact with the NPC, use the healing area, receive a scripted reward
   and retain inventory after reconnect and restart. Check identity and
   duplicate reward handling. Use the existing persistence owner.
9. **Final proof.** From Create > 3D, build a small village, add the pool,
   NPC and script, play with two clients, edit live and paused, save,
   restart, reopen and play again. Record pinned EXE/DLL identity, run IDs,
   journal paths, expected/actual values, rejected operations and human
   viewport acceptance. Link proof to each task and the integration issue.
   Keep unproven tasks open.

## Decisions and scope

The owner already selected folder-style projects, unique object identities,
Model/Folder selection, two rotation pivot modes, vertex > grid > surface
snap priority, continuous Play/Pause editing, two template update modes,
independent visual/physical materials and shared time. Follow the decision
log for boundaries. Open choices include project manifest details, numeric
precision targets, reparent defaults and singular transforms, conflict window,
permission overrides, pause scope and transient-state persistence, script
quotas and template state migration. Record proposals and obtain owner
decisions when needed. Keep the broader multiscale physics and media goals
in their own workstreams; the RPG milestone does not certify them.

## Build and evidence

Use the root dev-loop and coordination gates in AGENTS.md. Queue DLL change
notes before compiler-input saves; obtain an approved build request and
use the shared train where applicable. Never invoke a compiler or a second
loop. Read the build postmortem. Pin the published artifact and exercise
the actual UI/runtime; inspect the exact client and server events.jsonl.
Add bounded diagnostics at existing owners when evidence is missing.
Distinguish source, build, runtime and human acceptance. Preserve other
agents' processes and edits. Follow the changelog and proof gates.

The historical generation 1383 11/11 and 1372 77/77 checks cover limited
automated slices. They do not establish the final live workflow or visual
acceptance. Recheck current artifacts and do not reuse them as new proof.
