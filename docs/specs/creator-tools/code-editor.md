# MiMITA Code and World Editor

**Purpose:** specify an in-game workspace for creating worlds, editing Luau
scripts, and safely composing existing MiMITA game capabilities.
**Owner:** creator-tool integration for editor UX and transactions; the
[Luau world scripting spec](../mods/luau-scripting.md) owns the interpreter,
sandbox, lifecycle, and script API authority.
**Status:** DRAFT — target behavior contract.
**Does not:** expose arbitrary C++ calls, filesystem/network/OS access, or
client authority; replace the existing world-project, map, NPC, profile,
interaction, or dialogue owners.

## Product goal

Open a world project in the same `mimita.exe` used to play it. Edit its map,
objects, scripts, and assets in one workspace. A creator can make a new place,
connect safe game capabilities through documented Luau APIs, test the place,
save it, and reopen the same project. Scripts and project changes can be fixed
while the same executable and world session remain open.

The editor is a usable programming environment: it provides a project/script
hierarchy, syntax-aware Luau editing, API documentation and completion from the
approved capability registry, diagnostics with source locations, run/stop and
reload controls, and reversible world edits. The minimum target is authoring
the complete sandwich-shop loop in this spec; it is not a promise of every
VSCode or Roblox Studio feature.

## Shared code editing surface

The code editor is a reusable editing surface that other MiMITA tools embed:
the map, video, audio, animation, and other editors can open and edit their
code-backed resources through the same document, diagnostics, command, and
preview interfaces. Opening a resource such as `npc-behavior.lua` from its
owning tool opens that exact on-disk project file in the in-game editor. The
same project files are available to external editors and AI coding tools; all
writers converge through the existing project revision, validation, and
change-notification path. Import and export preserve the same source and
identity, rather than creating editor-specific copies.

A new game project opens as a blank world. The creator can add a source file
and build from there, or use the project GUI to create and reopen a named game
project. Project folder names and manifests remain owned by
`world-projects.md`; this editor does not define a competing path scheme.

The in-game terminal is a first-class authoring interface. A command issued in
the terminal, its editor button, and an AI-driven action invoke the same
command/action owner and report the same result. The GUI makes common commands
discoverable and easy to invoke; it does not duplicate their implementation.
The surface includes run, stop, pause, resume, and single-step simulation
commands. A time-aligned recording/TAS editor may use the same command and
input-event surface to author exact per-tick inputs; replay/TAS persistence and
deterministic playback remain owned by the replay specification.

The code view presents API documentation, examples, search, completion,
revision history, and the owning engine source behind each exposed API. The
documentation identifies the engine source and its revision so people and AI
agents can inspect, repair, fork, and contribute implementations. A shared
script library records source hashes, authorship, license, and contribution
ancestry so reusable work can be credited and traced into derived projects.

Project edits from disk, the in-game editor, or an AI tool use one revision and
conflict model. A collaborator must see the exact project/source hashes before
live collaboration applies edits. Mismatched revisions fail loudly with the
paths, hashes, and recovery choices; edits can be forked from a snapshot and
merged later. Conflict resolution belongs to the version-control/coordination
owner. A world may choose a version through its declared review or vote flow;
world-scoped admin authority may resolve that world without changing the
upstream project. Offline synchronization and peer-held durable content are
owned by the distribution/world-project specifications.

## Target game-authoring behavior

Luau is a human-readable composition surface over MiMITA's visible engine. A
creator can author a complete game or rewrite an existing mode by composing
small reusable capabilities, then fork that project and change its behavior.
Creators can also inspect and change the C++ implementation behind those
capabilities. The relation between editable C++ and the Luau API is recorded
as an open design decision in this spec and the Luau spec; neither document
assumes hidden engine behavior.

Scripts may subscribe to a common set of object, actor, input, interaction,
collision, and world events, then request actions through the owning engine
systems. For example, a touch event can request a part spawn, damage, knockback,
environment change, player-targeted UI, or sound. One event may drive several
of these operations. Contact, damage, physics, effects, replication, and player
profiles still have one authoritative owner each; scripting composes those
owners instead of creating parallel versions.

Physics authoring composes the engine's physical properties and simulation.
A creator may request extreme values, such as a cannonball launched at one
hundred times a typical cannonball speed, and observe the resulting contact,
destruction, sound, effects, damage, and knockback through their owning
systems. Grazing contacts and near misses remain distinct events; a near miss
may request the shared flinch response without being treated as a direct hit.
The intended world result comes from the authored physics and gameplay rules,
not from a scripted visual approximation.

Input scripts consume normalized game actions. Keyboard/mouse, controller,
mobile, NPC, and future-device inputs map into the same action vocabulary, so a
game rule reacts to `jump` or `move` rather than a specific key, button, or
touch gesture. Device-specific layouts and assistance remain configurable by
the owning input system.

Scripts are stored separately from the instances they affect. A script declares
its target kind and selection rule, then one script can bind to every matching
NPC, actor, object, or other selected group. Creators can narrow a binding to
chosen instances or choose an event/tick cadence for a target group. Changing
shared behavior means editing one script, not editing a copy attached to every
instance.

Server scripts may request authoritative game behavior through shared owners.
Client scripts run in a sandbox and control local presentation. The common
script communication model applies across human players, NPCs, monsters,
objects, devices, frame rates, and network conditions; differences are data or
authority context, not special communication mechanisms.

The server remains authoritative for shared state. Clients may predict a local
action for responsiveness, then reconcile against the server's accepted state
through the existing networking and prediction owners. Luau does not create a
second prediction or reconciliation system.

Valid script saves activate automatically at the next safe boundary. A creator
may also choose an explicit apply/restart flow for a mode that requires it.
Script reload and project/config change reactions are event-driven. They
activate when the relevant source or project event occurs, rather than relying
on a recurring poll. Simulation time remains expressed in game ticks internally
and can be displayed in seconds using the live server tick rate.

Script failures are visible in both the code editor and in-game notifications,
with the file, source revision, line, phase, and corrective guidance. The
failure remains visible until acknowledged or resolved, while the last valid
revision stays identified. The editor also exposes print output, warnings,
script activity, network events, and creator-selected inspected values.

The spec defines desired behavior; issues track implementation state, measured
limits, and remaining work. Product requirements do not become out of scope
because an implementation is unfinished or costly. This separation does not
remove the explicit authority, isolation, or evidence contracts below.

## Evidence contract

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `code_editor.workspace.opened` | A world project opens in the in-game editor | `pid`, `world_id`, `project_revision`, `script_count` | The workspace is inside the identified game process |
| `code_editor.workspace.folder_revealed` | The creator opens or reveals project files | `world_id`, `project_revision`, `action` (`open_folder`/`open_in_vscode`), `shown_in_explorer`, `workspace_layout` | The editable folder is discoverable in the selected tool |
| `code_editor.external_change.detected` | A project file changes outside MiMITA and the watcher sees its new hash | `world_id`, `relative_path`, `old_hash`, `new_hash`, `change_source` | External edits enter the same project revision path |
| `code_editor.external_change.applied` | An external edit validates and updates the open preview | `world_id`, `relative_path`, `source_hash`, `preview_revision`, `apply_latency_ms` | The running editor preview reflects the saved file |
| `code_editor.script.saved` | A script revision passes syntax and manifest validation | `world_id`, `script_id`, `revision`, `source_hash`, `api_version`, `capabilities` | The saved script is versioned and its authority is explicit |
| `code_editor.script.diagnostic` | An editor diagnostic is produced | `world_id`, `script_id`, `source_hash`, `severity`, `code`, `line`, `column` | Errors point to the actual source revision and location |
| `code_editor.world.play_started` | The edited project starts a test session | `world_id`, `project_revision`, `script_hashes`, `run_id` | Playtest uses the visible project revision |
| `code_editor.automation.committed` | Luau editor automation applies a validated batch | `world_id`, `script_id`, `source_hash`, `operation_count`, `transaction_id`, `undoable` | Scripted edits are bounded and undoable |
| `code_editor.live_reload.applied` | A valid script revision replaces the prior revision at a safe boundary | `pid`, `world_id`, `script_id`, `from_hash`, `to_hash`, `tick`, `reload_latency_ms` | Script correction took effect without restarting the process |
| `code_editor.project.reopened` | A saved world is reopened | `world_id`, `project_revision`, `content_hash`, `script_hashes` | World and scripts survived save/reopen |
| `code_editor.script.document.opened` | A project script document opens from the current project working copy | `world_id`, `script_id`, `revision`, `source_hash`, `project_revision` | The editor loaded the exact saved document revision |
| `code_editor.script.document.persisted` | A script edit is committed to the project working copy | `world_id`, `script_id`, `revision`, `source_hash`, `project_revision`, `operation_id` | The edit is durable and bound to the project revision |
| `code_editor.script.package.verified` | A versioned project is exported/imported with script content | `world_id`, `project_revision`, `tree_hash`, `script_count`, `script_hashes` | Script documents are included in immutable package integrity checks |
| `code_editor.scratchpad.opened` | The in-game Luau scratchpad opens over the active map editor | `pid`, `buffer_id`, `source_bytes`, `ui_config` | A multiline code surface is active inside the game process |
| `code_editor.scratchpad.run` | The creator presses Run on the current scratch buffer | `pid`, `buffer_id`, `run_sequence`, `source_bytes`, `succeeded`, `safepoints` | The visible source revision was sent to the shared Luau runtime |
| `code_editor.scratchpad.rendered` | The open scratchpad binds every required presentation element from its JSON layout and submits UI helpers | `pid`, `buffer_id`, `map_id`, `focused`, `layout_path`, `configured_elements`, `presentation_config_valid`, `panel_x`, `panel_y`, `panel_w`, `panel_h`, `source_x`, `source_y`, `source_w`, `source_h`, `ui_w`, `ui_h`, `draw_submitted` | Labels, geometry, colors, and fonts came from the live JSON layout and the editor submitted helpers; a captured live frame is still required to prove visible pixels |
| `ui.render.batch_flush` | The shared GUI renderer summarizes flushes at most once per second | `pid`, `interval_ms`, `flush_calls`, `empty_calls`, `draw_calls`, `vertices_submitted`, `last_vertex_count`, `failed_calls`, `failed_vertex_count`, `failure_reason`, `program`, `program_link_status`, `screen_uniform_location`, `ca_uniform_location`, `vao`, `vbo`, `framebuffer_width`, `framebuffer_height` | The renderer submitted aggregated vertices to `drawArrays`; it does not prove presentation or visible pixels |

### Bad events

| Event | When | Required fields | Means |
|---|---|---|---|
| `ui.render.batch_flush_failed` | UI resources, program link, required uniform, or draw submission prevents valid batch output | `pid`, `reason`, `vertex_count`, `program`, `program_link_status`, `screen_uniform_location`, `vao`, `vbo` | The shared batch cannot produce valid UI shader output |
| `code_editor.script.save_rejected` | Syntax, capability, or persistence validation fails | `world_id`, `script_id`, `source_hash`, `phase`, `reason` | The previous valid revision remains intact |
| `code_editor.script.runtime_failed` | A script fails while running | `world_id`, `script_id`, `source_hash`, `phase`, `error`, `tick` | The world continues without the failed script |
| `code_editor.api.denied` | A script requests an ungranted or unknown capability | `world_id`, `script_id`, `api`, `reason` | The sandbox boundary held |
| `code_editor.authority.denied` | A script attempts a protected game-state write | `world_id`, `script_id`, `field`, `context`, `reason` | Protected state was not changed |
| `code_editor.automation.rolled_back` | An editor automation batch exceeds limits or fails validation | `world_id`, `script_id`, `transaction_id`, `reason`, `rollback_result` | Partial invalid edits were not left behind |
| `code_editor.live_reload.rejected` | A revision cannot compile, validate, or activate | `pid`, `world_id`, `script_id`, `source_hash`, `reason`, `active_hash` | The last valid script remains active in the same process |
| `code_editor.scratchpad.limit_rejected` | The buffer exceeds the source cap or the editor action is used without an active map editor | `pid`, `buffer_id`, `source_bytes`, `limit_bytes`, `reason` | Oversized/unavailable editor work is rejected before execution |
| `code_editor.scratchpad.render_blocked` | The scratchpad is open but the map-editor UI gate skips its render call | `pid`, `map_id`, `map_editor_active`, `reason` | The exact pre-render visibility gate is identified |
| `code_editor.scratchpad.layout_invalid` | A validly parsed scratchpad layout omits a required presentation element or its required text/geometry | `pid`, `buffer_id`, `layout_path`, `missing_elements` | The scratchpad draws no feature-specific fallback GUI; fixing the JSON layout can restore it live |
| `code_editor.script.document.rejected` | A script document path, id, encoding, size, or revision is invalid | `world_id`, `script_id`, `source_hash`, `phase`, `reason`, `active_revision` | Invalid data cannot replace the last valid document |
| `code_editor.script.package.rejected` | Import/export detects a missing or mismatched script blob/hash | `world_id`, `project_revision`, `script_id`, `expected_hash`, `actual_hash`, `reason` | Corrupt or incomplete script content is not silently accepted |
| `code_editor.external_change.rejected` | An external project edit fails path, parse, capability, or asset validation | `world_id`, `relative_path`, `reason`, `active_hash` | The last valid project and preview remain usable |
| `code_editor.collaboration.hash_mismatch` | A collaborator's project or script revision differs from the selected base | `world_id`, `local_revision`, `remote_revision`, `relative_paths`, `local_hashes`, `remote_hashes` | Conflicting content is identified before either side silently overwrites the other |

### Accuracy indicators

- Every exposed API has one stable documentation/completion entry, capability
  name, version, implementation owner, and server/client authority declaration.
  No unmanifested C++ function is callable from Luau.
- Editor save/reopen preserves the project revision and script hashes exactly.
- One project revision identifies one deterministic sorted script manifest and
  exact source hashes; changing any script changes the project content hash.
- A rejected document save/import leaves the previous working copy and
  immutable version unchanged. Script paths cannot escape the project store.
- Successful script reload applies at the next declared safe boundary; failed
  reload leaves the prior hash active. No process restart occurs.
- All automation edits are atomic, undoable, and replayable from a transaction
  record. A failed batch changes zero committed project operations.
- Script CPU/memory and game frame/tick distributions are recorded under the
  Luau and integrated Creator Studio performance contracts.

## Design

### P0.1 — In-game Luau scratchpad

The first UI milestone is a visible, multiline scratch buffer over the existing
map editor, opened by the `code_editor` terminal command while map editing is
active. It uses `config/gui/code-editor.json` for panel, source, button, and
status geometry and colors. It edits an in-memory buffer only; this milestone
does not claim project persistence, script hierarchy, completion, or game API.
The Run button and the `code_editor run` terminal action call the same
`LuauRuntime::execute` owner as `luau_eval` and show the success or error
result. The terminal action runs the currently open in-memory buffer; it does
not provide a second interpreter or alter the source. A bad script leaves the
buffer editable and does not affect the world.

The input surface supports inserting and deleting text, newline insertion,
horizontal and vertical cursor movement, Home/End, selection, and clipboard
paste up to the runtime's 256 KiB source limit. Escape closes the scratchpad;
the `code_editor` command can reopen it. The panel runs only while the map
editor is active and is drawn through the JSON layout selected for that screen.
Every presentation value, including labels, colors, line-number/caret styling,
spacing, geometry, and fonts, is read from `config/gui/code-editor.json` on
each render through the shared hot-reload layout manager. User source and live
status values are data inserted into those configured elements. If a required
element is missing, the editor emits `code_editor.scratchpad.layout_invalid`
and skips drawing until the corrected JSON reloads; it does not substitute
feature-specific hardcoded presentation.

Good acceptance for this phase: open the panel in a live `mimita.exe`, edit and
run `return 6 * 7`, then run malformed source and an infinite loop. The same
client journal must show `code_editor.scratchpad.opened`,
`code_editor.scratchpad.run`, and the existing Luau success/failure events;
the failed runs must not close the panel or change map state. This is an
intermediate editor interaction milestone, not the project-backed code editor
acceptance below.

For repeatable backend verification and editor automation, `code_editor open`
opens the current map's scratchpad and `code_editor run` executes that buffer.
This terminal path proves current-buffer execution only; typing, visual
rendering, project persistence, and human interaction still require the UI.
The render event proves submission to UI drawing helpers only. Visible-panel
acceptance also requires a captured live frame from the same PID and run.

### P0.2 — Open a project script in the scratchpad

World projects already persist UTF-8 Luau source and metadata through the
existing `WorldProjectStore`. The `worldproject script-open <project-id>
<script-id>` action must load the exact working-copy document into the existing
scratchpad buffer instead of printing the source to terminal output. Keep the
project ID, script ID, source path, source hash, and project head attached to
that buffer. Run executes that visible buffer through the existing P0 sandbox;
it still has no MiMITA gameplay API and does not activate a world script.

Opening a document emits `code_editor.script.document.opened` with its current
script revision, source hash, and project revision. The scratchpad keeps the
document editable if execution fails. A plain scratchpad opened with
`code_editor open` remains unsaved and does not acquire project identity.
Project-backed save, live world-script activation, and runtime API bindings are
later stages; this phase must not claim them.

For this stage, `revision` is the immutable source SHA-256 because working-copy
documents do not yet have a separate revision counter. `project_revision` is
the containing project's manifest head. Do not interpret either value as a
save of edits made after opening.

Acceptance for this stage: open a persisted script in a live MiMITA client,
observe `code_editor.script.document.opened` with the manifest hash, run the
current buffer, and verify the Luau event has the same source byte count. No
process restart is allowed. The editor must remain on the same project/script
identity after a syntax or runtime failure.

### P0.3 — Save the loaded project script

`worldproject script-save-buffer` commits the active project-backed scratchpad
buffer through the existing `WorldProjectStore`. The buffer supplies its
stable project ID, script ID, path, source, base source hash, and base project
head. The store rejects a stale project head or changed/removed source hash;
the existing editor baseline stays dirty and the current immutable project
head is retained. A valid edit writes the working script manifest and creates
the complete content-addressed project version before the editor advances its
baseline, source hash, and project head. An unchanged buffer is a no-op and
does not create a redundant version. This stage persists source only; it does
not grant gameplay API access or activate a world script.

Good evidence: `code_editor.script.document.persisted` records the edited
source hash, script version, project head, and operation ID after the verified
version is current. Bad evidence: `code_editor.script.save_rejected` records a
read, validation, stale-revision, or persistence error; `rollback_result`
reports whether a failed version attempt restored the previous working
manifest. Acceptance requires one pinned MiMITA client to open a saved
document, edit and save it, then reopen or check it out and match source hash
and project head without restarting the EXE. A stale-head attempt must leave
the editor dirty and the current project head unchanged.

### P0.4 — One editable project folder for MiMITA and VS Code

The in-game **Create** action creates and opens a project in Map Editor.
**Save** commits a validated project version through `WorldProjectStore`.
**Open Folder** reveals the project's editable working folder in Windows
Explorer and shows its full path. **Open in VS Code** launches VS Code for that
same folder when installed; otherwise the editor still reveals the folder so it
can be opened manually. VS Code is not a runtime dependency and does not become
a second project writer.

The creator-facing folder layout is owned by
`docs/specs/world-projects/world-projects.md`. It contains `map.json`,
`project.json` (the project manifest), `assets/`, and `scripts/`. Immutable,
content-addressed versions remain managed by `WorldProjectStore`. External
file changes are validated and imported through that store before they affect
the preview or a saved revision. Paths must stay inside the selected project.
Invalid JSON, script metadata, or assets leave the active revision unchanged
and report the relative path and reason.

For `.luau` source edits, an OS file-change notification queues the changed
document. MiMITA waits for an atomic save to finish, reads and hashes the
complete file, validates its path and metadata, compiles it to Luau bytecode,
and stages the candidate revision. The editor preview applies a valid revision
at its next declared safe boundary. A bad edit keeps the last known-good source
and preview active. The watcher is event-driven; a bounded reconciliation scan
may recover missed notifications but is not the normal edit trigger. Measure
save-to-preview latency separately from the 60 Hz gameplay tick and 240 FPS
render targets.

Ctrl+S saves the focused script or map document in its owning editor, with a
visible dirty/saved state. Focus ownership must be clear so one keypress cannot
silently save the wrong document. VS Code's normal save uses the external-change
path. In-game Save commits a recoverable project revision; Open Folder always
reveals the folder the game actually uses.

Acceptance: create a project, reveal and open its folder in VS Code, edit and
save `scripts/<id>.luau`, observe the new source hash and successful preview
reload in the same MiMITA PID, then commit and reopen the project with matching
map, manifest, script, and asset hashes. Introduce a syntax error and an invalid
path; both preserve the last valid preview and project head. No C++/DLL build or
process restart occurs for a script-only edit whose APIs already exist.
Project ownership and external file validation follow
`R-WORLD-PROJECT-WORKSPACE-01`; script capability and safe reload follow
`R-LUAU-EDIT-01`.

### Project and authoring surface

- Use the existing `WorldProjectStore` identity, revision, fork, import/export,
  and draft paths. Do not create a competing world-project database.
- A project working copy owns editable script documents by stable `script_id`.
  The portable version manifest records each ID, safe project-relative path,
  byte length, SHA-256, script kind/context, API version, and declared
  capabilities. Source stays UTF-8 text; bytecode and native executables are
  never project content. Script entries are sorted by stable ID before hashing.
- A saved project version hashes the canonical map plus the canonical script
  manifest and every script source hash. The version hash is content-derived;
  changing source, metadata, or the script set creates a new immutable
  revision. Existing map-only versions remain readable without fabricated
  script entries. The exact version-ID migration and on-disk schema are an
  explicit owner-review decision below.
- Working-copy script edits are written only through `WorldProjectStore`'s
  atomic file/draft/version operations. Validate IDs, relative paths, UTF-8,
  per-document bytes, aggregate script bytes, hashes, API version, and
  capabilities before replacing working state. Import verifies every entry
  before publishing any project revision; failure is all-or-nothing.
- Recovery drafts include pending script operations and their source hashes;
  save/reopen and fork preserve document IDs, content, metadata, and lineage.
- Extend the existing map/world editor with a script hierarchy bound to the
  open project. Scripts are data files plus explicit metadata; never downloaded
  native executables.
- Provide syntax highlighting, parse diagnostics, search, API completion,
  inline API documentation, save/revert, and run/stop. Completion is generated
  from the same versioned capability registry enforced by the sandbox.
- World construction reuses existing map, object, asset, navigation, actor,
  interaction, inventory/profile, shop, and dialogue owners. Add a C++ binding
  only when the capability cannot be expressed through an existing owner.
- Editor automation uses a separate `editor` Luau context. It receives only
  explicitly selected project objects and approved editor operations, produces
  a preview/diff, and commits one atomic undoable transaction. It has no game
  server authority and cannot read or write arbitrary paths.

## Current state (2026-12-04)

- Luau 0.748 is pinned and built into the replaceable game DLL. Generation
  1030 and run `20261204_174051` prove one bounded terminal `luau_eval`
  execution, syntax/runtime failure reporting, and safepoint interruption. See
  `../mods/luau-scripting.md` and
  `docs/changelog/2026-12-04/20261204_1650-luau-p0-runtime-integration.md`.
- The in-game scratchpad source and JSON layout exist. Pinned run
  `20261204_230651` (client PID 18880, EXE build
  `2026-12-04T23:02:41.343781Z:a1d0757fd664182576b6f7b6f3b15949f7200247c297084e1b07aeb18cab016a`,
  client DLL generation 1042) created project `creator_goal_live_1204` and
  saved script `main` through `worldproject script-save`. The client journal
  records `code_editor.script.document.persisted` with source hash
  `fffe78611199b6a52147cb2c9ee236c07a3bb470db7771c65007aa4f34977b80` and
  project head `e2305cce8f475e516f819b665312d86a233f75ca20e9058c5a61d10df74e9023`;
  `working/scripts.json` contains the matching source hash and path. This proves
  command-level project script persistence only.
- Generation 1044, built by attempt
  `game-dll-20261204T233306870024Z-4412c3`, and pinned run
  `20261204_234000` (client PID 5640, same EXE build above) prove P0.2's open
  and run path. `code_editor.script.document.opened` reported the same source
  hash/revision and project head as the persisted document; the live frame
  showed `creator_goal_live_1204/scripts/main.server.luau` and `return 6 * 7`.
  `code_editor.scratchpad.run` retained project/script identity, source hash,
  12 source bytes, and `succeeded=true`. `code_editor.scratchpad.rendered`
  reported 10 configured elements, valid JSON layout, focus, and submitted
  drawing. Journal: `logs/2026-12-04/20261204_234000/client-01/events.jsonl`.
  This proves the project source opened and ran in one visible client; it does
  not prove edited-source persistence or game API/world-script activation.
- P0.3 buffer persistence is specified below and under implementation. The
  `script-save-buffer` source changes are not yet built or runtime-proven; the
  command-level `worldproject script-save` result above does not prove editor
  buffer persistence.
- No project script tree, capability registry, MiMITA game API, world script
  scheduler, or same-PID script-revision reload is implemented. The P0 harness
  and command-level persistence are not acceptance of the code/place editor.
- The P0.2 frame report is
  `docs/changelog/2026-12-04/creator-studio-p0-2-frame-report.json`.
  It captured 281 `PERFORMANCE_FRAME` rows: the distribution of
  `p95_frame_ms` has p50 4.109 ms, p95 5.644 ms, and max 11.541 ms; the p95
  exceeds the 4.167 ms 240 FPS budget. The 1,392 `performance.frame-slice` rows
  include a 1629.741 ms max startup/outlier slice. The companion server report
  captured 282 tick windows; `total_max_ms` p95 was 7.624 ms and max was
  70.986 ms. This run did not establish sustained 240 FPS or an every-tick
  60 Hz guarantee.
- Generation 1032 and run `20261204_183905` prove that `code_editor run` sends
  the current in-memory scratch buffer to the shared Luau runtime. The run
  emitted `code_editor.scratchpad.opened`, Luau success/compile/runtime
  diagnostics, and `code_editor.scratchpad.run`. It did not prove visible
  typing, persistent script documents, or project save/reopen. Run performance
  missed budget: 549/4727 client frames exceeded 4.167 ms (11.6%); 139/2020
  server ticks exceeded 16.667 ms (6.88%). See issue `issue-5534074d9309` and
  changelog `docs/changelog/2026-12-04/20261204-creator-studio-scratchpad-run.md`.
- Generation 1032 and run `20261204_185600` freshly prove the terminal-to-Luau
  path in the same pinned client PID 26268: `code_editor.scratchpad.opened`
  recorded `map_id=rl_arena` and `source_bytes=32`; `code_editor run` recorded
  `run_sequence=1`, `succeeded=true`, and one safepoint, bracketed by Luau
  compile/execution success events. This was the default in-memory buffer; no
  source was typed. The live screenshot after `mapeditor 1` and `code_editor
  open` showed a black scene with no editor panel even though the map-editor
  render path event was present. `MapEditor::render` calls
  `LuauCodeEditor::render`, but this run has no editor-render event, so the
  draw path is not yet observable and visual acceptance remains unproven.
  Computer Use keyboard injection failed with Windows access denied; the
  permitted Python fallback could not focus this game window and sent no text.
  Persisted reports are under
  `logs/2026-12-04/20261204_185600/creator-studio-*-measurement.md`.
  The frame report sampled 250 `PERFORMANCE_FRAME` windows: p95 across window
  p95 values was 4.366 ms and p95 across p99 values was 6.007 ms; the
  `performance.frame-slice` max was 1348.545 ms. The server-tick report
  sampled 251 windows, with `total_max_ms` p95 4.774 ms and max 23.284 ms.
  This zero-NPC Vehicle Arena Free Play run misses the integrated performance
  acceptance and does not represent the target editor workload.
- Generation 1033 and run `20261204_191721` prove that the exact client PID
  30676 opened the scratchpad and emitted `code_editor.scratchpad.rendered`
  with `draw_submitted=true`, focused state, nonzero panel/source rectangles,
  and 1024x768 UI dimensions. No `render_blocked` event occurred. A CUA frame
  from that PID still showed no editor or map-editor UI. A reversible magenta
  panel-color edit plus `gui_load config/gui/code-editor.json` also left the
  captured frame black; the original config bytes were restored. Because the
  render event does not include the resolved panel color or flush result, the
  config reload and GPU presentation steps remain unproven. The render helper
  call is therefore not visual acceptance.
  A source change now adds layout path, panel-element presence, color source,
  and resolved RGBA fields to this once-per-open event. It has not been built;
  generation 1033 and its screenshot still describe the prior event contract.
  The next pinned run must inspect these fields and still capture visible
  pixels; the event alone does not prove the GPU flush.
  Persisted measurements are `logs/2026-12-04/20261204_191721/creator-studio-frame-measurement.md`
  and `logs/2026-12-04/20261204_191721/creator-studio-server-tick-measurement.md`.
  Across 89 frame windows, p95 of `p95_frame_ms` was 4.647 ms and p95 of
  `p99_frame_ms` was 7.905 ms; maximum `frame_max_ms` was 24.027 ms. Across
  1062 server windows, p95 `total_max_ms` was 5.006 ms and the maximum was
  10127.060 ms. This zero-NPC editor-opening run misses the 240 FPS frame
  target and does not establish 60 Hz acceptance. Run `20261204_191721` was
  stopped through the root dev-loop and both owned PIDs exited.
- Generation 1034 and pinned run `20261204_200703` emit
  `code_editor.scratchpad.rendered` from client PID 26956 with
  `layout_path=config/gui/code-editor.json`, `panel_element_present=true`,
  `panel_color_source=layout`, RGBA `[0.025,0.035,0.055,0.96]`, nonzero panel
  and source bounds, and `draw_submitted=true`. A same-PID captured window was
  still entirely black, so configuration resolution/helper submission do not
  prove visible rendering. The fresh zero-driver five-NPC TDM run also missed
  performance: its live journal rollup showed 14,141/96,459 frames over
  4.167 ms (14.66%), 1,058/20,400 server ticks over 16.667 ms (5.19%), six
  ticks over 100 ms, and a 3,086.032 ms maximum tick. Persisted measurements
  are `logs/2026-12-04/20261204_200703/creator-studio-frame-measurement.md`
  and `logs/2026-12-04/20261204_200703/creator-studio-server-tick-measurement.md`;
  this workload is diagnostic and fails the integrated performance contract.
  The next bounded renderer event is specified in `../gui/guiv2.md`; its
  source is not yet built, and visible pixels remain unproven.
- Generation 1035 and pinned run `20261204_202839` emitted the scratchpad
  opened/rendered events from client PID 4988. The shared flush event then
  reported 1,200-1,800 draws per second, 2.9-5.2 million vertices per second,
  nonzero program/VAO/VBO handles, 1024x768 framebuffer dimensions, and no
  missing-resource failures. The same-PID CUA frame was still entirely black.
  `postfx_direct 1` and `world_solid_red 1` also left the captured window black;
  both debug toggles were reset to 0. A `postfx.pass` row during bypass showed
  valid FBO/shader/viewport state, while `postfx.fbo-probe` read black at the
  world center before PostFX. The new event does not report UI program link
  status or required uniform locations; a follow-on source edit adds those
  fields, but it is not yet built. If they are valid, continue the trace through
  frame swap before drawing a conclusion about presentation.
  Measurements for this TDM/atdm test are persisted in
  `logs/2026-12-04/20261204_202839/creator-studio-frame-measurement.md` and
  `creator-studio-server-tick-measurement.md`: 1,410 frame slices with p95
  frame-p95 6.362 ms and max frame 5,068.912 ms; 292 tick windows with p95
  maximum 49.741 ms, max 3,058.597 ms, and four stall events. It failed the
  240 FPS/60 Hz target. The owned server/client were stopped after preserving
  the reports.

### Reuse map and implementation gaps

Read-only source audit on 2026-12-04:

| Capability | Existing owner/evidence | Binding and gap |
|---|---|---|
| Create, version, fork, import, and export a world project | `WorldProjectStore` in `src/worldproject/world-project-store.cpp`, including `createFromMap`, `saveVersion`, `fork`, `importPackage`, `exportPackage`, and draft methods | Keep this as the only project-file writer; add script/package metadata through its versioned project data |
| Edit map objects and place content | `MapEditor` in `src/mapeditor/map-editor.cpp`; module boundary already uses the plain-data types in `src/modules/api/map-editor-api.h` | Expose approved operations through the editor transaction layer; do not call GUI/private C++ methods from Luau |
| Route NPCs to world targets | `NavigationRequest` and `navigationRequestToGoal` in `src/npc/npc-nav-request.*`; `NpcNavigator` in `src/npc/npc-navigator.*` consumes shared `NpcGoal` | Add a server-authorized goal request only if no existing caller path accepts authored register targets; reuse this path and its stuck/replan behavior |
| Store money and item counts | `RpgProfileStore::setGold`, `setItem`, snapshots, and server session profiles in `src/rpg/rpg-profile-store.*` | `setGold`/`setItem` alone do not prove an atomic, idempotent multi-item combination/reward transaction. Extend the existing profile owner if the shop contract needs that operation; do not write profile fields from Luau directly |
| Combine sandwich ingredients and accept orders | The shop spec defines atomic purchase/reward expectations, but the source search found no runtime `rpg.shop.purchase.applied` or inventory-combine owner in `src` | Implement only a narrow shared item/profile transaction through existing owners; record order ID/idempotency and before/after revisions |
| Show actor/NPC dialogue | `chat-bubble.cpp` currently consumes `Player` actors; `actor-chat-and-emotion.md` is the target contract and reports no NPC speech runtime | Extend the common server-authored actor-chat path; voice generation is an optional adapter from `live-voice-generation.md` |

Source search performed: `rg -n -i "combine(Items|Item|Ingredient)|inventory.*(add|remove|combine)|grantGold|addGold|gold.*grant|profile.*currency|navigateTo|navigate_to|request.*path|npc.*(goal|target|destination)|addChatMessage|speech" src config docs/specs/gamemodes/rpg-vertical-plan.md docs/specs/creators/npc-dialogue-and-shop.md docs/specs/data-saving/rpg-world-profile-sync.md`. Positive controls included `navigationRequestToGoal`, `RpgProfileStore::setGold`, and `setItem`. This is a bounded search; it does not establish missing behavior outside the listed roots.

### Runtime authority and reload

The Luau spec owns execution ordering, context, API calls, budgets, sharing
approval, and failure isolation. Server scripts request operations through
existing authoritative owners; client scripts remain presentation only. The
editor compiles and validates a new script revision before dispatching it to
the current runtime. Activation occurs at the owner-defined tick/frame
boundary. If validation or activation fails, retain the last valid revision
without restarting `mimita.exe` or disturbing other scripts.

### Sandwich-shop acceptance world

Build the sample place using the editor and documented existing capabilities:

1. NPC customers pathfind to the register through the existing NPC navigation
   owner through the bounded Luau goal request and request one of three
   configured sandwiches.
2. The player enters the back room and combines/drags available ingredients to
   assemble the requested sandwich through the shared interaction path and
   existing RPG profile owner. If no current generic recipe transaction exists,
   add it to that owner as one atomic, idempotent operation; do not add a
   parallel inventory store.
3. The player serves the assembled order. The customer reacts using the
   server-authoritative actor-chat owner, including visible above-head text;
   optionally synthesize it through the selected TTS preset.
4. The server grants the configured money through an idempotent RPG profile
   transaction keyed by order ID, exactly once for the accepted order.
5. Customers and orders repeat indefinitely. Invalid, duplicate, or wrong
   orders do not grant money; a stuck NPC or failed script is diagnosed and
   does not crash the world.

The world behavior is authored in Luau and project data wherever possible.
Only missing generic capabilities may require C++; do not add a second
navigation, reward, inventory, chat, or interaction system to simplify the
sample.

## Failure modes

- Parse or capability validation error: show location and preserve last saved
  and running revisions.
- Runtime error, budget overrun, or memory cap: disable only the failing script
  context, emit the bounded Luau failure event, and keep the world running.
- Project save failure: retain the prior revision and report the cause.
- Automation error: roll back the entire pending edit transaction.
- World uses an unavailable API version: identify the missing capability and
  leave the world open with scripts disabled rather than guessing a substitute.

## Acceptance

1. Open/create, save, close, and reopen a world project in the running game;
   edit map data and a Luau script and verify project and script hashes.
2. Discover the current allowlisted API through editor completion and docs;
   call a valid capability and deliberately request unapproved APIs including
   filesystem, process, network, secrets, and protected server-state writes.
   Valid operations work through their existing owners; all forbidden calls are
   denied and journaled.
3. Make a valid script change and a deliberately broken change. The valid change
   becomes visible in the same `mimita.exe` PID without restart; the broken
   revision is rejected and the last working behavior remains active.
4. Use editor Luau automation to perform a repeated project edit, preview it,
   commit it as one undoable transaction, undo/redo it, and trigger a failing
   batch that leaves no partial changes.
5. Author the sandwich shop entirely through the in-game world/code editor and
   run at least 100 orders followed by a 30-minute soak. Verify customer
   navigation, three order choices, ingredient assembly, chat, and exactly-once
   money rewards from server-owned journals.
6. Record frame/tick distributions and script resource use under the Creator
   Studio performance acceptance. Record human interaction acceptance
   separately from source, build, and journal evidence.

## Open decisions

1. The pinned Luau dependency and basic game-DLL harness are implemented.
   Remaining sandbox acceptance (immutable globals, isolation, memory-cap
   failure, hostile inputs, supported compiler coverage, and measured binary
   growth) is tracked in `../mods/luau-scripting.md` before enabling APIs.
2. The capability registry schema and API versioning migration need agreement
   from world-project, NPC, interaction, RPG, dialogue, and networking owners.
3. Exact client/server in-process test-world isolation and safe reset behavior
   need agreement with the world-project and dev-loop owners.
4. **Blocking phase 1 storage decision:** `WorldProjectStore::saveVersion`
   currently keys a version by canonical map SHA-256, while `readVersion`
   requires that ID to equal the map hash; `tree_sha256` currently covers only
   map hash plus dependencies. Decide with the world-project owner whether to
   preserve that identifier and introduce a separate tree revision ID, or
   migrate new project versions to a tree-hash ID while continuing to read
   existing map-only IDs. Also agree the manifest/version schema, draft shape,
   package file list, path and size caps, and atomic import/promotion behavior.
   Phase 1 implementation is not agreed until this is resolved in both specs.
5. How should the editable C++ engine surface relate to Luau capabilities?
   The desired product makes engine implementation visible, editable, and
   forkable, while scripts compose its behavior and client code remains
   sandboxed. The user selected reviewed C++ bindings with generated docs;
   define the metadata and review path with the scripting and capability owners.
6. Which owner defines the version vote, merge, and world-admin override UX for
   a live collaborative project, and what outcomes of a vote are valid?
   The editor requires a loud hash mismatch and fork/merge recovery; it does
   not assign conflict authority based on network latency.

## Decision log

### 2026-12-04 — Open persisted scripts through the existing scratchpad

Decision: bind the saved world-project document into the current Luau
scratchpad so creators can inspect, edit, and run the selected source in one
in-game editor surface. `WorldProjectStore` remains the only project document
owner. This phase adds no game bindings and does not mark an edited buffer as
saved or running in the world; project-backed save and world-script lifecycle
remain separate proof gates.

Rationale: the current project store already versions and hashes scripts, while
`script-open` only prints them. Reusing the current scratchpad avoids a second
editor/runtime and makes the gap measurable with existing document and runtime
events.

Evidence/context: user context `ctx-5762bdd1075c`; issue
`issue-5534074d9309`; pinned project persistence run `20261204_230651`.

### 2026-12-04 — Save project-backed scratchpad edits through the store

Decision: save the active project document with its base source hash and
project head as optimistic concurrency checks. Advance the editor's clean
baseline only after `WorldProjectStore` verifies and advances the immutable
project version. A stale or failed save keeps the source dirty and the prior
project head current; saving unchanged source is a no-op.

Rationale: project documents and revisions already have one atomic owner. The
editor must not report clean state when source did not reach that owner, and a
stale save must not overwrite newer project content.

Evidence/context: user goal and issue `issue-5534074d9309`; contract
`docs/specs/world-projects/world-projects.md`.

### 2026-12-04 — Instrument the scratchpad visibility gate

Decision: report the map-editor early-return gate when it blocks an open
scratchpad, and report one render event after the editor submits its draw calls
for each open. Keep screenshot evidence as the separate proof of visible pixels.

Rationale: the pinned run recorded open and run events but its captured frame
showed no panel. Source tracing found the editor render call is inside the
gameplay UI frame, while `MapEditor::renderUI` can return before reaching it.
The new bounded events distinguish that gate from a completed helper submission
without treating either event alone as visual acceptance.

Evidence/context: run `20261204_185600`; issue `issue-5534074d9309`.

### 2026-12-04 — Luau is the selected scripting direction for this goal

Decision: advance Luau world scripting and a Luau-backed in-game code/place
editor as required Creator Studio capabilities. Expose existing game functions
only through versioned, allowlisted capability bindings owned by existing
systems; support an isolated, transactional editor-automation context.

Rationale: the user selected Luau and asked for in-game code authoring,
repetitive editor actions, and a new authored place. This decision removes the
prior request-level direction gate, but does not approve an unreviewed
interpreter dependency or unsafe API surface.

Evidence/context: user context `ctx-5762bdd1075c`; tracker
`issue-5534074d9309`.

### 2026-12-04 — Record P0 runtime proof without claiming an editor

Decision: treat generation 1030 as the bounded interpreter-harness milestone;
keep the code-editor, project persistence, capability, gameplay, and live-edit
acceptance pending.

Rationale: the `luau_eval` terminal command ran in a pinned game DLL and
produced success, parser failure, and safepoint-budget events, but no editor
workspace events or project script behavior exist.

Evidence/context: build `game-dll-20261204T173050798662Z-31ca4c`, run
`20261204_174051`, proof `task-proof-f063b20b7621`, issue
`issue-5534074d9309`.

### 2026-12-04 — Project-backed scripts are versioned project content

Decision: script documents are first-class, hashed text content inside the
existing world-project working copy, immutable versions, drafts, forks, and
packages. Do not create a second script store. The project revision must cover
the complete script set and metadata as well as map content; old map-only
revisions remain readable. Keep the exact revision identifier migration open
for owner review because the current store equates version ID with map SHA-256.

Rationale: the editor must create and reopen real script-backed places, and
scripts must travel with those places under the same integrity and ownership
rules. The current store has the right ownership but its version hash contract
is map-only, so changing it without a reviewed migration would break existing
projects.

Evidence/context: user goal `issue-5534074d9309`; current storage path
`WorldProjectStore::saveVersion`, `readVersion`, and `exportPackage` in
`src/worldproject/world-project-store.cpp`.

## Migration phases

0. **P0.1 in-game scratchpad:** JSON-laid-out multiline source editing and Run
   over MapEditor, with source cap and live good/bad event proof. No project
   persistence or engine API.
1. **Project-backed script documents:** stable script IDs, hashed content,
   working-copy save/reopen and immutable-version export through
   `WorldProjectStore`; this requires the world-project spec and owner to agree
   on content hashing and manifest representation before implementation.
1a. **P0.2 project script open:** load a persisted working-copy script into
   the existing scratchpad and run it in the same visible client. This is
   proven on generation 1044; editing still does not persist back to the
   project.
1b. **P0.3 save the open script:** commit the edited scratchpad buffer through
   `WorldProjectStore` with source-hash and project-head conflict checks. This
   slice is not yet built or runtime-proven.
2. **Full project workspace:** script tree, syntax-aware editing, save/revert,
   diagnostics, API docs/completion, and safe run/stop/reload controls.
3. **Versioned capabilities and sandbox lifecycle:** reviewed read-only
   bindings, then owner-backed server/client operations and failure rollback.
4. **Editor automation and sandwich-shop place:** atomic reversible edits and
   end-to-end authoring through existing gameplay owners.

### 2026-12-04 — P0.1 JSON-driven scratchpad is the next editor milestone

Decision: put the first multiline Luau source surface inside the existing
MapEditor, use a JSON layout and named `code_editor` terminal action, and call
the already-owned `LuauRuntime::execute` for Run. Keep project persistence,
game APIs, and world execution for later separately reviewed phases.

Rationale: this puts editable code and its real runtime in the one game process
using existing GUI, terminal, and Luau owners while the project-script storage
contract is still being defined. The in-memory buffer is explicitly a
milestone, not the final code editor or the Creator Studio acceptance.

Evidence/context: pinned P0 build `game-dll-20261204T173050798662Z-31ca4c`, run
`20261204_174051`, issue `issue-5534074d9309`.

### 2026-12-04 — Add a repeatable scratchpad execution action

Decision: add `code_editor run` as an alternate invocation of the open
scratchpad's current buffer, routed through the existing `runSource` and
`LuauRuntime::execute` owners.

Rationale: the editor needs a repeatable host control for automation and
runtime evidence. This does not replace the Run button, create another runtime,
or claim source editing and visual acceptance.

Evidence/context: issue `issue-5534074d9309`.

### 2026-12-04 — Keep scratchpad presentation in hot-reload JSON

Decision: require all scratchpad labels, geometry, colors, fonts, spacing, and
caret/line-number styling to come from `config/gui/code-editor.json`, with the
shared layout manager as the hot-reload owner. A missing required element is
reported and omitted rather than replaced with feature-specific C++ GUI.

Rationale: the shared GUI contract requires JSON-defined presentation, and
Creator Studio edits must remain fixable in the running process. This keeps
content/status as editor data while allowing the creator to correct layout and
style without restarting `mimita.exe`.

Evidence/context: GUI contract `docs/specs/gui/guiv2.md`; goal issue
`issue-5534074d9309`.

### 2026-12-07 — Make the project folder the shared creator workspace

Decision: the in-game editor and external editors work on one visible project
folder, with `WorldProjectStore` validating and versioning changes. Add Create,
Save, and Open Folder actions; use file-change events for external edits,
validate and compile scripts before staging them, and apply valid revisions at
safe boundaries. A reconciliation scan is fallback only.

Rationale: creators need a quick save-and-see loop while project hashes,
recovery, capability approval, and last-known-good behavior keep one owner.
Script-only edits do not build the C++ DLL when their registered APIs already
exist.

Evidence/context: user context `ctx-f83b660f8d0a`, issue
`issue-5534074d9309`; `WorldProjectStore` and the Luau editor own current
project/script persistence. This is the desired contract, not runtime proof.

### 2026-12-08 — Make the code editor a shared engine-authoring surface

Decision: define the code editor as a reusable document and command surface
embedded by other creator tools, backed by real project files that also work
with external editors and AI agents. Luau composes common engine events and
actions; game input is normalized across devices; scripts hot-activate at a
safe boundary; and editor diagnostics, API/source documentation, reusable
script provenance, and collaboration hashes are visible to creators. The
project goal includes games that replace or fork existing modes and combine
capabilities in new ways.

Rationale: the user wants code to be a first-class way to create whole games,
with the editor serving map/audio/video/animation tools as a shared component.
The disk file and the in-game document must be one source of truth that people
and AI can inspect and change. The engine should remain understandable and
forkable, and higher-level editor actions should reuse the same command/API
owners.

Evidence/context: user context `ctx-24f4ce201a71`; issue
`issue-5534074d9309`. The C++ extension/security boundary and live-collaboration
vote/merge authority remain open decisions above.

### 2026-12-08 — Expose C++ capabilities through reviewed bindings

Decision: a C++ function becomes available to Luau through an explicit,
reviewed capability registration. The registration declares its owner,
source/revision, execution context, capability, input/output schema, failure
behavior, and evidence event. The registration generates the Luau binding,
API documentation, and editor completion from the same metadata. A Lua script
cannot reflect over arbitrary C++ symbols or expose a function by name alone.

Rationale: the user chose reviewed C++ bindings with generated documentation
and still wants the engine source visible, editable, and forkable. One
reviewable declaration makes the script surface powerful and understandable
without turning client sandboxing into unrestricted native execution.

Evidence/context: user answer following `ctx-24f4ce201a71`; issue
`issue-5534074d9309`. Binding generation and source-to-live activation remain
implementation work tracked by the linked issues.

## Related specifications

- [Creator Studio integration](creator-studio.md)
- [Luau world scripting](../mods/luau-scripting.md)
- [World projects](../world-projects/world-projects.md)
- [NPC dialogue and shops](../creators/npc-dialogue-and-shop.md)
- [Actor chat](../npc-behavior/actor-chat-and-emotion.md)
- [RPG profiles](../data-saving/rpg-world-profile-sync.md)
