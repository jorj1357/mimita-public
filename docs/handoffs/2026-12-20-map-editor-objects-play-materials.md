# Map Editor object insertion, Play/Pause and surface footsteps

Issue `issue-1fde7fee00b1`, related to `issue-da1892ae15d6` and `issue-565902eed8a7`.
This is the requested behavior and implementation plan. Assets are staged in the repository. UI, simulation and audio integration remain to be implemented and proven.

## Current behavior

* `MapEditor` renders a fixed context menu with Add Attachment, Anchor, Unanchor, Remove Attachment and Close. `createAttachment` creates a child block and a MapAttachment record. This is different from a selectable transform point.
* The existing authored rope owner and `editor` requests support a rope between authored objects. The right-click menu does not yet provide the requested point-based workflow. Inspect the actual rope solver and authoring paths before extending them.
* `setFreezeWorld` and the editor freeze flag exist. The current editor spec marks `R-MAP-EDITOR-SIM-01` partial. Freezing the local world path does not prove a paused authoritative session with live editing and chat.
* `config/materials.json` has default, wood, steel, concrete and foundation density and structural properties. Friction/restitution exist on physical parts. Surface sound mapping and shared footstep selection are still missing from the observed player paths, which play generic walk sounds.
* The supplied files were copied to `assets/sound/surfaces/grass.mp3`, `metal.mp3` and `woodplastic.mp3`. They are placeholders awaiting audio integration. Preserve their source names and record provenance for distribution review.

## Required behavior

1. Right-click an object or its explorer row. Add Object opens on click or after 15 consecutive client ticks hovering the arrow. Reset the timer on leaving; permit keyboard navigation, scrolling and dismissal. Show a focused search field at the top, case-insensitive filtering, empty results and alphabetical group ordering. Include Constraints (Rope, Spring, Rod, Weld, Motor, Attachment), GUI (ScreenGui and supported GUI objects), Utilities (Script and supported values/tags). Keep categories and entries backed by the shared type registry and expose only implemented types. Identify and track missing types explicitly.
2. Adding an Attachment creates a small selectable point under the selected object. Show an expandable child row, green point marker, local transform and world focus with F. Support move/rotate/scale through the same transform owner as other objects. Preserve multiple children, including nested values and attachments, stable IDs and parent links across undo/redo and save/reopen. Parenting must reject cycles and invalid references. Define point scale behavior explicitly.
3. Add a Rope, select its two attachment references through the GUI or commands, set a 20 m length and inspect endpoints. Anchoring belongs to the physical part. A dynamic child must fall until the rope is taut and swing under gravity. Use the shared physical constraint owner and persist local attachment frames and references. Reject missing endpoints and invalid lengths.
4. Map Editor has visible Play/Pause. Play advances the authoritative simulation in the same editable world. Pause freezes the world at its current simulation tick, including falling bodies and constraint motion. Editing, camera, chat, file transfer, save and UI continue. Resume continues from the frozen state without a jump. Define host permission and replicated pause state for shared sessions. Keep Stop/reset separate from Pause.
5. Route GUI actions, command bar, Luau editor API and external agent requests through the same validated operations. Expose discovery and typed schemas, stable IDs, results, revisions and undo. Track unsupported GUI types and actions explicitly. Do not grant world scripts unrestricted editor access.
6. Use the existing material/surface owner for density, friction, restitution and other physical properties. Make presets editable and persistent. Bind surface walk sounds to grass → grass.mp3, metal/steel → metal.mp3, wood/plastic → woodplastic.mp3. Select by the actual supporting surface, for local and remote actors and NPCs. Keep fallbacks bounded and avoid duplicate footsteps. Sound selection should be configurable without a C++ rebuild.

## Ordered work

* **Contract** — Update the routed editor, world-project, physics, Luau and materials specs. Inventory existing type and command owners, GUI support and persistence. Specify hover timing, transform/parent semantics, units, pause authority and events before implementation.
* **Insertion and hierarchy** — Extend `src/mapeditor/map-editor.cpp` context menu and explorer using existing UI input ownership. Introduce or reuse a type registry and shared ID-based creation/parenting operations through world edit and project storage. Add typed value children and attachment transforms. Wire command/Luau discovery.
* **Rope workflow** — Extend the existing authored rope and constraint owners to accept attachment IDs and local frames. Add endpoint picking and property editing. Validate, undo, delete and serialize references together.
* **Continuous simulation** — Trace the actual client and server tick owners. Implement authoritative pause/resume and UI controls without stopping communication or editor updates. Verify edits made while paused appear in the same world on resume. Reuse existing mode/authority paths.
* **Surface audio** — Extend the material/surface data owner and the shared ground-contact path to retain real material identity. Route player, remote and NPC step playback through one surface sound selector using the existing audio loader. Audit GLB and block material assignment and fallback. The three supplied assets are staged.
* **Proof** — Run a pinned game through the root dev-loop. Exercise GUI and equivalent commands, measure runtime state, save and reopen in a fresh process. Record build SHA, journal, screenshots and human review separately.

## Acceptance evidence

* Hover 14 ticks does not open the submenu, 15 does. Click opens immediately. Search filters groups and entries and clears correctly.
* One block has 100 attachment children with unique IDs. Expand, select, F-focus and transform a point, add a value under it, undo/redo, save/reopen and compare references.
* Create two parts, two points and a rope through GUI and through commands. Check the same authored data. Observe a falling body, pause at a recorded tick, sample unchanged position over subsequent wall time, edit a property while paused, resume and observe motion. Test both clients with host permission and chat/file transfer.
* Walk across grass, metal and wood/plastic. Record selected material, actual asset, actor and event with no duplicate sound. Test unknown surface fallback and missing asset. Listen in the visible game.
* Reject stale requests, invalid parent cycles, missing endpoints and invalid lengths without partial changes. Deliberately break one assertion and restore it. Persist measurements and distinguish human acceptance from automated proof.
