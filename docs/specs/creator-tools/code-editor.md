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
- Script CPU/memory and game frame/tick behavior are measured and recorded in
  the implementation issue; they do not limit authored gameplay values.

## Design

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
  hashes, API version, and capabilities before replacing working state. Measured
  storage operating limits belong in the implementation issue and never cap
  gameplay values. Import verifies every entry
  before publishing any project revision; failure is all-or-nothing.
- Recovery drafts include pending script operations and their source hashes;
  save/reopen and fork preserve document IDs, content, metadata, and lineage.
- Extend the existing map/world editor with a script hierarchy bound to the
  open project. Scripts are data files plus explicit metadata; never downloaded
  native executables.
- Scripts bind many-to-many to actor/object kinds and instances. The hierarchy
  shows bindings and a "used by" view so one shared script serves a kind
  without being copied per instance, and one kind may use several scripts.
- The public library is the world-project dependency surface (scripts, models,
  sounds, and other assets) with provenance; it is not a separate package
  format.
- Provide syntax highlighting, parse diagnostics, search, API completion,
  inline API documentation, save/revert, and run/stop. Completion is generated
  from the same versioned capability registry enforced by the sandbox.
- Runtime errors repeat in-game as tips and in the editor with source file,
  line, revision, and a suggested next step; a rejected revision leaves the last
  valid one active.
- The editor and runtime expose an in-game feedback/issue action that creates a
  repo issue with project, script, revision, and diagnostics and notifies the
  configured Discord/site channel. It is rate-limited and excludes secrets.
- World construction reuses existing map, object, asset, navigation, actor,
  interaction, inventory/profile, shop, and dialogue owners. Add a C++ binding
  only when the capability cannot be expressed through an existing owner.
- Editor automation uses a separate `editor` Luau context. It receives only
  explicitly selected project objects and approved editor operations, produces
  a preview/diff, and commits one atomic undoable transaction. It has no game
  server authority and cannot read or write arbitrary paths.

### Agent action parity (2026-12-10 review)

- Every human GUI action must be callable as a terminal command that invokes
  the same command/action owner. A GUI button, a terminal command, and an
  external AI agent action are three callers of one owner, never three
  implementations.
- External agents (OpenCode, ChatGPT tools, local scripts) edit `.luau` files
  through the normal project revision path and use an `agent.*` command group:
  project create/open/save/list, script write/attach/list/reload, input
  hold/scroll/press, run/stop/pause, events tail, and `agent.ui.press` for
  actions with a registered stable id (no arbitrary coordinate clicks in v1).
- Every agent command returns `terminal.command.completed` with a request id and
  a bounded result, is rate-limited, and never prints secrets. Agent input may
  be used in networked games and applies only to the sending player; in-game AI
  is a later caller of the same surface, not a separate system.
- Full review and acceptance:
  [`docs/specs/moving-physical-objects/physics-playground-phase-review.md`](../moving-physical-objects/physics-playground-phase-review.md).

## Existing owners / reuse map

### Owner-specific integration notes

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

The Luau spec owns execution ordering, context, API calls, host safety, sharing
approval, and failure isolation. Server scripts request operations through
existing authoritative owners; client scripts remain presentation only. The
editor compiles and validates a new script revision before dispatching it to
the current runtime. Activation occurs at the owner-defined tick/frame
boundary. A valid save auto-activates at that boundary; an optional Apply/stop
flow is available for intense sessions. If validation or activation fails,
retain the last valid revision without restarting `mimita.exe` or disturbing
other scripts.

### Sandwich-shop acceptance world

The sandwich-shop sample demonstrates the editor and shared capabilities; it is one example, not a limit on the games creators can author:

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
- Runtime failure or host-safety containment: identify the script and reason,
  isolate the affected context, emit the Luau failure event, and keep the world running.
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
5. Author a representative complete game from a blank project. Verify touch,
   actor behavior, interactions, physics, UI/audio, and shared state use their
   common owners and that the project can be forked and edited.
6. Record runtime measurements and measured operating limits in the issue.
   Record human interaction acceptance separately from source, build, and
   journal evidence.

### v1 editor output and reload (2026-12-10)

#### R-CODE-EXPLORER-SELECTION-01 — Explorer selection and hover (2026-12-27)

Every visible project, service, section and script row can be selected.
Click the row to select it with the same blue highlight used for world objects.
Click the disclosure control to expand or collapse a section. Double-click a
script to open it in the shared code editor. Selecting a project row clears
world-object selection, and selecting a world object clears project selection.
The inspector identifies the selected project row and shows script metadata
when a script is selected. Hovering any explorer row draws a 2-pixel border
around the row. Its color is configurable through the map-editor GUI layout.
The border follows the same row hit area used for selection and disappears
when the pointer leaves. Selection remains visible while hovering.

Proof events are map-editor.explorer.selection and
map-editor.explorer.hover (on changes only). The selection event identifies
the row kind and key. The hover event identifies the same row, or an empty
key on exit. A bad result is a selected row without its highlight or a
hover event for a different row than the border. Verify script selection,
opening, section expansion, world selection and hover entry/exit in the
running editor. Runtime and human visual acceptance remain open until observed.

Decision log: 2026-12-27, user request in context
ctx-84eb28212325. Reuse the existing
outliner highlight and layout color so all rows share interaction feedback.

Runtime evidence: isolated run 20261227_051859, generation 1630, client journal
logs/2026-12-27/20261227_051859/client-01/events.jsonl. The script hover
and selection appeared at sequences 10076 and 10478, hover exit at 12642,
and service selection at 13186. This headless run verifies event routing.
Visual appearance and human acceptance remain open. Evidence is linked to
issue-0211d7a1c5bf.

#### R-CODE-EXPLORER-OUTPUT-01 — Project explorer and output workflow (2026-12-19)

Decision from context `ctx-71a0cad02c54` on issue-565902eed8a7

- Show the active project in the object explorer with 2D, Audio, Code,
  Video, 3D and ServerScriptService sections. These are views of existing
  project resources. Empty sections do not imply a new storage format.
- ServerScriptService lists the project's server scripts by stable script ID.
  Double-click opens the same document in the shared code editor. Creating
  a script through the service uses the world-project script store and a
  collision-free ID, with the default display name Script.
- Ctrl+S in a project code document saves its source through the existing
  project script transaction. Ctrl+S in the world editor saves the project.
  Preserve unsaved text on conflicts and report the rejection.
- Show a bounded output pane below the source, including the active journal
  path, script diagnostics, and the last valid revision when reload fails.
  Read the canonical journal; do not create a second output file. Display
  local editor errors immediately even when the script has not run.
- Scratchpad Run executes in a restricted standalone VM. World scripts need
  the authoritative world runtime and declared capabilities. Running a
  project document starts Play Test after saving, or reports why it cannot.
  Keep the document and output visible during Play Test. Saving again uses
  the same project transaction for the running server's live reload. Closing
  the document restores gameplay input.

Proof requires creating and opening a script from the explorer, saving with
the focused Ctrl+S, running in Play Test, and seeing the diagnostic and journal
path. Invalid source must show the reason and preserve the last valid runtime
revision. Reopening the project must retain the script. Human viewport
acceptance remains separate.

The editor exposes an output pane that reads the same runtime diagnostics as the
terminal: `script_id`, project-relative path, source hash, line, phase
(`compile`/`runtime`/`capability`), and message. A rejected revision keeps the
last-good script active and remains listed as a diagnostic. The pane is display
only; it calls no second validation path.

`working/scripts/*.luau` is the readable document surface. A bounded
reconciliation scan (100 ms) detects an external save, validates and hashes it
through `WorldProjectStore`, and activates it at the next server tick. The
events are `code_editor.external_change.detected`, `.applied`, or `.rejected`
and `code_editor.live_reload.applied`/`rejected`; `reload_latency_ms` is
detection-to-activation. This does not rebuild C++.

## Open decisions

1. The capability registry schema and API versioning need agreement
   from world-project, NPC, interaction, RPG, dialogue, and networking owners.
2. Exact client/server test-world isolation and safe reset behavior
   need agreement with the world-project and dev-loop owners.
3. Define project revision identity over the complete map, script, and asset
   tree while preserving the ability to read existing project versions.
4. Live collaboration voting, merging, world-scoped admin overrides, and
   offline/decentralized content recovery are a separate specification/issue.
   The editor requires a loud hash mismatch and fork/merge recovery; it does
   not assign conflict authority based on network latency.

## Decision log

### 2026-12-08 — Creator contract: reusable editor, many-to-many bindings, feedback, separate programs

Decision: the code editor is a reusable component embedded by the map,
animation, audio, video, and NPC editors, with one on-disk document path shared
by in-game, external, and AI writers. Scripts bind many-to-many to kinds and
instances, show a "used by" view, and are not copied per instance. A valid save
auto-activates at the owner boundary, with an optional Apply/stop flow. Runtime
errors repeat in-game and in the editor. The editor exposes an in-game
feedback/issue action to the repo and configured Discord/site channel. The
public library is the world-project dependency surface with provenance.
Sub-second C++ source editing is a separate later hot-module program, not part
of Luau v1. Collaboration voting/merging/offline sync is a separate
specification/issue.

Rationale: the user wants one shared script per kind, near-zero edit-to-behavior
latency, a direct feedback path when a capability is missing, and a shippable
first Lua delivery without bundling the C++ hot-edit or distributed-collaboration
programs.

Evidence/context: user contexts `ctx-24f4ce201a71` and `ctx-c74d3f8766f7`;
issue `issue-5534074d9309`.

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

## Dependency order (not a schedule)

1. Resolve project identity and revision ownership in WorldProjectStore.
2. Keep scripts as project-relative source with stable identity, metadata, hashes, and import/export lineage.
3. Validate source and registered capabilities, compile a candidate, and activate it at the next safe boundary while retaining the prior revision.
4. Expose new C++ behavior only through reviewed registrations that generate bindings, docs, completion, and evidence metadata.
5. Prove the complete workflow through visible game behavior and owner events, including save, reload, fork, conflict recovery, and human review.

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


### 2026-12-20 — Code-first agent authoring

Decision for issue `issue-da1892ae15d6`, user context `ctx-f24d680db917`.
External agents and people should operate on the same open editor documents and
world operations. The user wants to see agent edits live in the code editor and
world, including a physical sphere-and-rope scene. Reuse the existing command
channel, project store, Luau host and editor owners. Disk-only edits leave
unsaved buffers invisible. Direct arbitrary engine calls bypass revision,
permission and undo handling. A shared scoped operation interface supports
both GUI and code callers while preserving those controls.

The proposed contract and ordered proof plan are in
[the agent handoff](../../handoffs/2026-12-20-creative-agent-authoring-bridge.md).
The implementation must prove revision-checked live buffer edits, matching
saved and activated hashes, atomic world operations, and physical rope
behavior with save/reopen. Reject stale, unauthorized and invalid requests
without changing the document or world. These are target requirements and
remain unproven until the linked issue passes its runtime and human gates.

#### R-EDITOR-SYNTAX-01 — Luau source coloring

The shared Luau document view colors keywords, strings, comments and numbers
using the code editor layout palette. Other text uses the source text color.
Long bracket strings and comments retain their classification across lines.
Coloring is presentation only and never changes source bytes, cursor offsets,
selection or the validation result. This editor currently opens Luau documents;
other languages need their own lexer when supported.

The rendered event reports the language and visible colored span count.
Zero colored spans is valid for plain text. Missing palette entries fall back
to the source text color. A failure is source mutation or a multiline token
losing its color at a line boundary.

Decision log, 2026-12-25. The user requested language coloring to make
scripts easier to read. Use a presentation-only Luau lexer and the existing
layout palette so edits and execution keep the same buffer. A separate
formatted buffer would complicate cursor and revision ownership. Verify by
opening a script containing keywords, comments and multiline strings and
checking the rendered event and visible colors while editing.

#### R-EDITOR-AGENT-01 — Discoverable scoped editor requests

The `editor <json>` command is the external-agent request surface over the
existing host terminal/command queue. It accepts `op`, optional `request_id`,
optional `project_id`, optional `capabilities` (`editor.buffer`,
`editor.world`, `editor.project`) and op-specific arguments. `discover`
returns the same schema used by successful requests. Every request emits
`editor.request.completed` or `editor.request.rejected` with `request_id`,
`op`, `ok`, `reason`, `error`, result, and stable object/revision fields.
Unknown operations, wrong project, missing granted capability, invalid JSON
and invalid values reject without changing the document or world.
Good events: `editor.request.completed` with `ok=true`; bad events:
`editor.request.rejected` and missing `result` fields.

#### R-EDITOR-AGENT-02 — Live revision-checked buffer editing

`buffer.get` reads the open `gSource` buffer, returning `buffer_revision`,
`source_hash`, `saved_source_hash`, `dirty`, project/script IDs and source.
`buffer.replace` requires `expected_revision` and/or `expected_hash`; it
applies the full-text or range replacement through the editor's normal undo
history on the game thread and immediately updates the visible buffer.
Stale revision/hash rejects with `stale_revision`/`stale_hash` and unchanged
text. Human typing, undo, redo and agent edits all advance the same revision.
`buffer.save` uses `saveActiveProjectScriptBuffer` and returns the saved hash
and dirty=false. Events: `code_editor.buffer.inspected`,
`code_editor.buffer.agent_applied`, `code_editor.buffer.agent_rejected`,
`code_editor.buffer.agent_undo`, `code_editor.buffer.agent_redo`,
`code_editor.buffer.inspected`.

#### R-EDITOR-AGENT-03 — Authored world objects, ropes and runtime physics

`world.create` creates an authored block/sphere by stable ID through
`MapEditor::createAuthoredBlock` with one undo entry; `world.connect` creates
an `AuthoredRope` through `MapEditor::createAuthoredRope`. Blocks serialize
`density` in kg/m^3; ropes serialize `from`, `to`, `length` in metres.
Invalid IDs, shapes, endpoints, lengths and cycles reject with no partial
change. `world.inspect`, `world.list`, `world.undo`, `world.redo`,
`project.save` and `project.open` use the existing map/project owners.
On the authoritative server tick, unanchored authored spheres spawn as dynamic
`PhysicalEntitySystem` parts with density-derived mass, and enabled ropes add
one-sided maximum-distance `ConstraintType::Rope` constraints whose endpoints
are local anchors or a fixed world anchor for anchored blocks. The runtime
emits `editor.runtime.spawned` and bounded `editor.rope.sample` events with
endpoint positions, distance, limit, excess, mass and velocity. A sample is
within tolerance when distance <= length + 0.25 m. Deleting a block/rope or
editing the authored document resynchronizes the runtime from the single
`MapConfigRegistry` owner.

#### R-EDITOR-AGENT-03 extension (2026-12-23, issue-dc2a22c7ef0a)

`editor` / Luau `mimita.editor.request` accepts canonical object paths as well as unambiguous stable IDs for inspect/list/select/transform/rename/delete/property/folder operations. All operations route to the same MapEditor/MapConfigRegistry validation and undo transaction as GUI and terminal; failures reject with no partial mutation. Selection getters and reusable selection tools return stable ids/paths so scripts can operate on the current selection. Good events: `editor.request.completed` with the resolved path/kind/id and one undo entry; bad events: path bypassing validation, duplicate object store, or script-only mutation path.

## Gold reference for live authoring

The user reported their first experience of a plain-language AI request
becoming a running in-game Luau creation. See
[AI to a live Luau creation](../../gold/2026-12-21-ai-to-live-luau-creation.md).
The feedback also reports a hot-reload crash. Runtime verification and crash
diagnosis remain open.

### R-EDITOR-SCROLL-01 — Text zoom and document navigation

The code editor exposes + and - buttons for source text zoom. Zoom changes
source text, line spacing and caret size together, within readable bounds.
Wheel input over the source viewport scrolls that viewport without moving
the caret. Page Up and Page Down move the caret by a visible page. Home and
End move to the beginning and end of the entire file, with Shift extending
the selection. Editing and keyboard navigation reveal the caret; wheel
scrolling must remain independent of it.

Good evidence includes `code_editor.view.zoom`, `ui.scroll.wheel` and
`code_editor.view.navigate` with before/after offsets and cursor positions.
Bad behavior includes the viewport snapping back after wheel input or a
neighboring panel receiving the wheel. Check long files, both limits and
two window sizes.

Decision log 2026-12-27 — ctx-3cc6ffe6017c. Reuse shared scroll ownership and
JSON-defined buttons. Keep viewport position independent of the caret so
creators can read elsewhere without changing their editing position.

### R-EDITOR-TEXT-01 — Text cursor and selection

Hovering editable source shows the shared I-beam pointer. Clicking positions
the caret and dragging selects text in either direction. Draw the selection
behind syntax-colored text, including across lines. Ctrl+A selects the entire
buffer, Ctrl+C copies, Ctrl+X cuts, and Ctrl+V pastes through the existing
clipboard and undo owners. Buttons, scrollbars and covering windows retain
pointer ownership. Release a drag when the editor closes.

Existing owners / reuse map: UiInputOwnership resolves the topmost region and
applies the I-beam; the code editor owns the buffer selection and caret. The
shared text input draws its selection using the same highlight color.

Good events: ui.cursor.text_hover records entry and exit, and
code_editor.view.selection records selection changes and clipboard actions.
Check selected byte bounds and cut buffer lengths in a pinned live run. Bad
behavior includes a text cursor over a covering button, unhighlighted selected
text, or cutting outside the selected range. Selection endpoints stay on UTF-8
character boundaries.

Decision log 2026-12-27 — issue-09e028b063bc. Reuse the existing cursor and
clipboard owners and add visible selection because keyboard selection already
exists in the editor.

### R-EDITOR-LINE-01 — Whole-line selection and comments

Double-click selects the complete source line, including its newline when
present. Holding the second click and dragging extends selection by whole
lines in either direction, retaining the initial line. A single click and
drag retains character selection. Ctrl+/ toggles Luau line comments on the
caret line or all selected lines. Preserve indentation and apply the operation
as one undo step. A selection ending at the start of the next line excludes
that next line.

Existing owners / reuse map: the code editor owns selection, buffer revisions
and undo. Adapt ImGuiColorTextEdit's line-selection mode to the existing
byte offsets and rendering. Its reference and MIT notice are recorded in
CREDITS-AND-INSPIRATION.md.

Good evidence includes code_editor.view.selection with line_select and
line_drag bounds, and code_editor.view.comment with action, line count and
before/after byte lengths. Check upward and downward drags, selection of the
last line, indentation, mixed comments and undo. Bad behavior includes a
partial line on a line drag, changing an unselected next line, or losing
indentation.

Decision log 2026-12-27 — issue-0990ca8d4556, ctx-bdf5dfa1fc76. Adapt the
reference's line-selection mode, with double-click selecting lines as
requested. Toggle mixed selections by commenting only uncommented nonblank
lines; uncomment when all nonblank lines are commented.
