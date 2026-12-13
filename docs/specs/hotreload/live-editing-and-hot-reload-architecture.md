# Live project editing and hot reload

Status: DRAFT — target contract for owner review.
Owner: hot reload and world-project runtime.
Companions: [`hotreload.md`](hotreload.md),
[`../mods/luau-scripting.md`](../mods/luau-scripting.md),
[`../world-projects/world-projects.md`](../world-projects/world-projects.md),
[`../creator-tools/code-editor.md`](../creator-tools/code-editor.md),
[`../cross-platform/cross-platform-support-program.md`](../cross-platform/cross-platform-support-program.md),
[`../distribution/distribution.md`](../distribution/distribution.md).

## Purpose

Define the creator-visible contract for editing a running MiMITA world and
getting the accepted change to the selected server or server group without
interrupting play. This specification joins the script, asset, map, and native
module contracts while leaving each subsystem's detailed implementation with
its owner.

## Scope and boundaries

This specification covers automatic change detection, validation, revision
identity, target selection, multiplayer propagation, live activation, state
continuity, rollback, and proof in `events.jsonl`.

It does not define editor UI layout, account authentication, a particular
network transport, the app-launcher release protocol, or implementation dates.
The running `mimita.exe` is not replaced in place. App and launcher executable
updates remain owned by the launcher/distribution specifications and activate
outside the running game. Native game behavior may use replaceable code modules
under the hot-reload contract.

## Evidence contract

All events use the common event envelope and are bounded to change edges,
sampled diagnostics, or 1 Hz aggregates. A live edit is not considered applied
because a file changed or a candidate compiled: the selected runtime must emit
the activation event and a behavior-specific result for that revision.

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `live_edit.source.detected` | A completed external, in-game, or agent-authored save is found | `world_id`, `project_id`, `path`, `source_hash`, `origin`, `base_revision` | The saved bytes and writer are identified |
| `live_edit.candidate.validated` | The candidate passes source, API, capability, asset, and compatibility checks | `candidate_revision`, `content_tree_hash`, `changed_paths`, `target_scope`, `result` | The exact candidate is eligible for activation |
| `live_edit.peer.ready` | A selected server or client has staged and verified required content/code | `peer_id`, `platform`, `candidate_revision`, `required_hashes`, `ready` | A recipient can use the selected revision |
| `live_edit.revision.activated` | The server commits the candidate at its declared safe tick | `world_id`, `from_revision`, `to_revision`, `content_tree_hash`, `tick`, `target_scope`, `ready_peer_count` | The active world revision changed without restarting the session |
| `live_edit.script.reloaded` | A changed server script begins executing | `script_id`, `from_hash`, `to_hash`, `tick`, `server_id` | The server is running the intended script revision |
| `live_edit.asset.mirrored` | A selected client has verified and mounted a changed asset | `asset_id`, `asset_hash`, `project_revision`, `client_id` | The client is presenting the same project asset revision |
| `live_edit.state.preserved` | Existing world entities remain valid across activation | `revision`, `entity_count`, `state_schema`, `mismatch_count` | Entity identity and carried state survived |
| `live_edit.behavior.observed` | A behavior-specific event occurs under the new revision | `revision`, `source_hash`, `owner_event`, `tick`, `entity_id` | The change has a visible/runtime effect |
| `live_edit.rollback.completed` | The creator or host restores the last-good revision | `from_revision`, `to_revision`, `tick`, `state_preserved` | Recovery completed without ending the session |

### Bad events

| Event | When | Required fields | Means |
|---|---|---|---|
| `live_edit.candidate.rejected` | Parse, compile, capability, schema, asset, or compatibility validation fails | `candidate_revision`, `path`, `phase`, `reason`, `active_revision` | The candidate was rejected and the prior revision remains active |
| `live_edit.peer.mismatch` | A selected participant lacks a required hash/API/module revision | `peer_id`, `expected_revision`, `actual_revision`, `reason` | The selected rollout is not in agreement |
| `live_edit.state.migration.rejected` | Existing state cannot be preserved or migrated safely | `entity_id`, `from_schema`, `to_schema`, `reason`, `active_revision` | Activation must not replace the active revision |
| `live_edit.pause.detected` | A live edit causes a world tick or player session to stop | `world_id`, `duration_ms`, `revision`, `cause` | Continuous-play requirement failed |
| `live_edit.active_hash.diverged` | A server or client executes a revision other than the selected active revision | `peer_id`, `expected_hash`, `actual_hash`, `context` | Participants are executing mismatched content/code |

### Accuracy indicators

- Simulation ticks and player sessions continue through candidate validation,
  transfer, activation, and rollback; a live-edit-caused pause count is zero.
- A selected server group reports one committed content revision per rollout.
  Each server reports its own revision until it has committed; no group-wide
  success is claimed early.
- Server-authoritative script changes produce zero client-side authoritative
  writes. Clients converge through the existing authoritative state path.
- Existing stable entity IDs and declared persistent state fields have zero
  unexplained loss or duplicate creation across activation.
- Local Luau source-save-to-active-change meets the current sub-second target
  in its declared measurement profile; external transfer, native-module build,
  staging, activation, and first visible result are measured as separate spans.
- For pathfinding changes, the owner-level NPC evidence includes vertical
  position/route validity, not only horizontal proximity. Numeric tolerances
  remain owned by the NPC/navigation rule.

## Current owner facts

- Luau owns authored decisions and invokes only registered engine capabilities;
  server scripts own shared gameplay decisions and client scripts own local
  presentation. See `R-LUAU-EDIT-01` and the Luau capability registry.
- World-project content already has versioned project/script identities and
  content hashes. The world-project owner defines project persistence and
  package layout.
- The hot-reload contract owns safe game-module activation, ABI boundaries,
  state transfer, and same-process proof. It does not authorize replacing the
  running EXE.
- The cross-platform program owns the platform/device support matrix. Each
  platform-specific native artifact must identify its compatible API and
  content revision; a platform claim is not accepted without its own evidence.

## Terms

- **Working copy:** mutable creator files on disk, including scripts, maps,
  JSON, models, audio, animation, and other project assets.
- **Candidate revision:** immutable snapshot of changed files and their
  dependency hashes, not yet active in the world.
- **Active revision:** candidate committed by the authoritative server at a
  declared safe tick.
- **Target scope:** the current world session, or a creator-selected group of
  servers that opted into a named project rollout.
- **Last-good revision:** the most recent revision that completed activation
  and has not been rolled back.
- **Persistent world state:** state owned by entities/world systems rather than
  by a replaceable script or native code generation.

## Rules

### R-LIVE-EDIT-01 — Save starts validation automatically

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | project script/content saves | `creator-tools/code-editor.md`; `LuauRuntime`, `WorldProjectStore` | - | 2026-12-10 |

Numbers: none; source_hash identifies saved bytes and is an event field, not a config key.
Good events: `live_edit.source.detected`, `live_edit.candidate.validated`.
Bad events: `live_edit.candidate.rejected` with active revision preserved.
Falsifier: a completed Ctrl+S needs an Apply action or a partial write can
replace the active revision.
Pending: issue-495b31431059

Saving a project file from VS Code, Notepad, another external editor, the
in-game editor, or an authorized agent creates a candidate automatically. No
separate Apply button is required for the normal workflow. The watcher waits
until the write is complete, groups only files from the same completed save
operation, hashes the bytes, and validates the candidate outside the fixed
simulation tick. Duplicate file notifications for the same bytes create one
candidate. A rejected candidate never overwrites the last-good working or
active revision.

### R-LIVE-EDIT-02 — One revision covers the dependent project change

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | scripts, configuration, maps, actor presets, and referenced assets | `world-projects/world-projects.md`; `WorldProjectStore` | - | 2026-12-10 |

Numbers: none; content_tree_hash identifies the exact revision and is an event field, not a config key.
Good events: `live_edit.candidate.validated`, `live_edit.asset.mirrored`.
Bad events: hash mismatch, missing dependency, or silent substitution.
Falsifier: two different asset byte sequences can be accepted under one
revision identity.
Pending: issue-495b31431059

The revision identity covers the changed script, configuration, map geometry,
actor preset, sound, model, animation, weapon presentation, and other referenced
assets needed by that change. Every referenced asset is content-addressed and
validated against its manifest. A model, sound, or script is never silently
substituted with different bytes under the same identity.

### R-LIVE-EDIT-03 — The server owns shared gameplay behavior

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | multiplayer scripts and shared gameplay state | `mods/luau-scripting.md`; networking script/runtime owners | - | 2026-12-10 |

Numbers: zero client-authoritative writes from server-context behavior.
Good events: `live_edit.script.reloaded`, `live_edit.behavior.observed`.
Bad events: `live_edit.active_hash.diverged`, `luau.client.state_write`.
Falsifier: a client must execute a server-only NPC decision to see the
authoritative NPC result.
Pending: issue-495b31431059

Server-context Luau runs NPC decisions, mode rules, movement choices, attacks,
and shared world mutations through registered authoritative engine owners.
Changing a server-only NPC script does not require each client to execute or
download that script. Clients continue receiving authoritative actor/world
state through the existing replication path. A client-context script or asset
is transferred and hash-verified only when that client must execute or present
it locally.

### R-LIVE-EDIT-04 — The creator selects rollout scope

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | single-world and selected multi-server rollouts | `distribution/distribution.md`; world-project distribution owner | - | 2026-12-10 |

Numbers: none; ready_peer_count is reported rollout state, not a config key.
Good events: `live_edit.peer.ready`, `live_edit.revision.activated`.
Bad events: `live_edit.peer.mismatch` or a false group-success report.
Falsifier: a server not selected by the creator receives or activates the
revision.
Pending: issue-495b31431059

The creator can activate a revision in the current server/world, or select a
group of servers running that project. A server joins a group rollout only
when authorized and opted in. Each world session stages and validates the same
revision identity, then commits independently when its required participants
are ready. A target that cannot accept it keeps its previous active revision
and reports why; the group reports partial progress until every selected
target has committed.

### R-LIVE-EDIT-05 — Activation preserves uninterrupted play and state

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | live script, asset, map, and module activation | `hotreload/hotreload.md`; `WorldProjectStore`; entity state owners | - | 2026-12-10 |

Numbers: `live_edit.pause.detected` count is zero; local Luau save-to-active
target is at most 1,000 ms under the declared measurement profile.
Good events: `live_edit.revision.activated`, `live_edit.state.preserved`,
`live_edit.behavior.observed`.
Bad events: `live_edit.pause.detected`, `live_edit.state.migration.rejected`.
Falsifier: the world stops ticking or an entity loses required state because a
valid candidate was activated.
Pending: issue-495b31431059

Validation, compilation, and transfer happen while the world continues to
simulate. A valid candidate commits at the next safe server tick after all
required assets and code for that target are ready. Existing world/entity
identity and important state survive: health, position, velocity, orientation,
target, action/state-machine phase, timers, inventory, and other fields declared
by the owning state schema. New scripts/modules read persistent state through
stable IDs and explicit versioned schemas; they do not retain pointers into the
previous runtime generation. If migration cannot preserve required state, the
candidate is rejected and the previous revision keeps running.

Map edits become visible to players and NPCs under the same project revision.
NPCs keep their entity state while their navigation owner updates routes against
the new map, including vertical level/height validity. Changes to a mode,
actor preset, weapon, animation, sound, model, or hitbox update their owning
systems without resetting unrelated match state.

### R-LIVE-EDIT-06 — Failure leaves the last-good revision running

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | candidate rejection and rollback | Luau, project storage, and hot-reload owners | - | 2026-12-10 |

Numbers: zero active-revision changes after candidate rejection.
Good events: `live_edit.candidate.rejected`, `live_edit.rollback.completed`.
Bad events: active code/content changes after rejection or rollback loses
declared persistent state.
Falsifier: an invalid candidate replaces any part of the active revision.
Pending: issue-495b31431059

Syntax/API/security/budget/compatibility errors are shown with path, line,
phase, and reason. The old script or module continues running. Asset hash or
transfer failure leaves the previous asset mounted. An explicit rollback is a
new revision transition at a safe tick and preserves current world state where
the schema permits. No error path silently falls back to different behavior.

### R-LIVE-EDIT-07 — Native C++ edits are coordinated per platform

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | live native module changes in multiplayer sessions | `hotreload/hotreload.md`; `cross-platform/cross-platform-support-program.md` | - | 2026-12-10 |

Numbers: one committed source revision across all selected compatible runtime
platforms; no EXE replacement while running.
Good events: `live_edit.peer.ready`, `game.generation.activated`,
`live_edit.state.preserved`.
Bad events: `live_edit.peer.mismatch`, `live_edit.state.migration.rejected`,
`live_edit.active_hash.diverged`.
Falsifier: a selected participant executes incompatible code or loses the
prior generation when its candidate is rejected.
Pending: issue-495b31431059

The target architecture supports creating a new native engine/game capability
in C++, building compatible candidate modules for the participating platforms,
and activating those modules while connected sessions continue. Every module
artifact is bound to a source/build identity, ABI/API version, platform,
content revision, and state schema. All nodes that execute the changed shared
code stage and verify matching artifacts before that session's common safe-tick
commit. If a required node cannot load or migrate the candidate, that session
keeps the prior generation; other selected world sessions may commit
independently. The rollout reports per-session progress and never claims
agreement before it is proven. The EXE/resident host is updated through its
separate launcher path and is never overwritten while running.

## Design and ordering

1. A save notification creates a candidate snapshot identified by project ID,
   base revision, changed paths, content-tree hash, capability/API versions,
   and author identity. AI-authored files enter through the same workspace and
   validation path as human edits.
2. The owning systems validate their parts: Luau parses/compiles scripts;
   project storage validates manifests and hashes; actor/map/animation/weapon
   owners validate references; native module owners validate ABI and platform
   artifacts. Validation does not mutate active state.
3. The creator selects the current session or an opted-in server group.
   Permissions are checked for that scope before any target receives an
   executable or authored candidate.
4. Each selected target begins staging immutable required content promptly and
   reports readiness. A
   server-only logic change requires server readiness plus no client script
   execution; clients continue to receive authoritative results. Client-side
   assets/scripts require matching content hashes and API versions before use.
5. The authoritative server commits the candidate at the next safe tick and
   records the active revision. Relevant clients mount matching assets/scripts
   without pausing the simulation. Native code that executes on multiple
   platforms uses one rollout revision with platform-specific artifacts.
6. The world keeps running. Persistent data remains in world/entity owners;
   script/module-local state is exported and imported only through explicit
   schemas. Journals record activation, first behavior event, state continuity,
   and any rejection or rollback.

## Permissions and authority

The session host automatically has host/admin authority for that session.
Authenticated owners/admins and other users granted the required permission
may edit, publish to the current server, or request a wider project-server
rollout. Project ownership, server hosting, and update permission are distinct
claims. Every action is checked by the authoritative owner; Lua code, a local
file edit, or possession of an asset hash does not itself grant permission.

The exact scope and source of owner/admin roles (account-wide versus per-world,
and how roles are delegated/revoked) remain open for owner review. Until that is
resolved, implementations must use explicit session/project-scoped grants and
must not infer global permission from a local host role.

## Failure modes

- Incomplete/unstable file write: wait for the write to settle; do not compile a
  partial candidate or overwrite the active copy.
- Syntax, API, capability, resource, or schema error: show the precise error;
  leave the previous revision active.
- Missing/incompatible asset or platform artifact: keep the prior active
  revision on the affected target and identify the missing hash/platform.
- State export/import failure: abort activation for that target; keep old state
  and old code together.
- Server disconnect or update-owner loss during staging: candidate remains
  inactive and recoverable; active world continues.
- Group rollout disagreement: report each target's active revision and
  readiness. Never conceal a mixed state or claim full rollout.
- Runtime regression after commit: authorize rollback to the last-good content
  or code revision, preserving current state where its schema supports it.

## Performance budgets and evidence

The local Luau source-save-to-active target is at most 1,000 ms under the
declared measurement profile. Report file-change detection, candidate
validation/compile, tick-boundary wait, activation, and first behavior-specific
event separately. Remote asset transfer and per-platform native-module
preparation are measured separately by byte count, participating targets, and
network conditions; they do not pause gameplay or change the active revision
before required targets are ready. Use the owner-specific 240 FPS / 60 Hz
budgets during realistic script, NPC, and asset workloads.

All runs pin the executable/build identity, game generation, project revision,
source and asset hashes, server/client roles, platform, run ID, and exact
`events.jsonl` path. A journal replay must reproduce the same edit order,
activation tick, revision identity, and authoritative outcomes. Human visual
or gameplay review remains separate from build and runtime evidence.

## Acceptance

1. While five clients remain in one running mode, save a server-context NPC
   script from an external editor. The server compiles and activates its new
   hash at a safe tick; all clients remain connected and observe authoritative
   NPC behavior without receiving or executing the server-only script.
2. Save a script with a syntax/API error. The editor/output pane shows the
   exact file and reason; the old script continues running and the world stays
   usable.
3. Replace an NPC preset with a new monster definition containing a model,
   animation, weapon, sound, and behavior. Clients verify the required asset
   hashes; existing entities preserve their stable IDs and required state.
4. Edit map blocks while the mode is running. Clients and NPC navigation use
   the committed map revision; NPCs do not route to a false target based only
   on X/Y when its Z level is invalid.
5. Select one running server, then select an opted-in group of servers. Verify
   the exact scope, staged hashes, active revision on every target, and honest
   partial-readiness reporting when one target rejects the candidate.
6. Change a native C++ capability and activate compatible platform modules in
   a live session. Verify the common revision, per-platform artifact identity,
   safe state migration, uninterrupted ticks, and rejection/rollback behavior.
7. For all scenarios, inspect pinned server/client `events.jsonl` journals and
   replay the edit/activation/outcome sequence from its project and source
   hashes. Report build, runtime, and human-observed results separately.

## Open decisions

- Whether account roles are global or project/world scoped, and how ownership
  and delegated permissions are revoked.
- The trust/signature and review model for distributing executable C++ module
  artifacts across platforms.
- The state schema and compatibility policy when an edit intentionally removes
  an entity, component, script, or asset that currently owns live state.
- The authoritative topology for worlds without one central host.

## Review checklist

- Review ownership and event names against `luau-scripting.md`,
  `world-projects.md`, `networking.md`, `hotreload.md`,
  `hotness-matrix.md`, `cross-platform-support-program.md`, and
  `distribution.md`.
- Confirm external editor and AI writes share one project working copy and
  produce stable revision identities.
- Confirm no duplicate script, state, packet, or asset owner is introduced.
- Confirm the complete target remains independent of implementation dates;
  rollout phases and current gaps live in linked issues.
- Resolve open permission and rollout decisions before marking this contract
  agreed.

## Migration phases

The target is the complete contract above; these dependency layers describe
what each proof must cover, not optional or time-deferred behavior:

1. Save-to-candidate validation and last-good Luau activation for one running
   server.
2. Full project revision identity for maps, actors, scripts, configurations,
   and imported assets, with state continuity.
3. Server-authoritative multiplayer activation and prompt content mirroring to
   connected clients, including group rollout selection and per-session status.
4. Cross-platform native module staging, state migration, agreement, activation,
   and rollback; app/launcher EXE replacement stays on its separate lifecycle.

Implementation order, owners, current gaps, and proof status are tracked in
`issue-495b31431059` and its dependency issues. Completion of an earlier layer
does not narrow or defer the full target.

## History: attempts and related regressions

This contract records creator intent and acceptance requirements. No runtime
attempt or implementation proof is claimed here. Preserve any failed
activation, state-loss, or multiplayer-divergence occurrence in the appropriate
append-only regression record and linked issue.

## Related issues

- `issue-495b31431059` — Lua-first architecture and distributed live content.
- `issue-693dc91ad59b` — launcher release updates and live-edit integration.
- `issue-fda56f1c0561` — sub-second native C++ iteration.
- `issue-5534074d9309` — Luau creator/runtime capability program.

## Decision log

### 2026-12-10 — Live edits cover the full running project

Decision: the intended live-edit surface includes mode rules; NPC behavior and
presets; maps and blocks; imported models, audio, animations, sounds, weapons,
and presentation; and native C++ capabilities. An ordinary external-editor or
in-game save starts validation automatically. Valid content activates without
stopping the world, preserves important entity/world state, and is visible to
the selected server or server group. Invalid content keeps the last-good
revision running and reports the error. Server-owned scripts run on the server;
connected clients receive authoritative results and only receive script bytes
when they need client-context behavior. The target also includes coordinated
live native modules for participating platforms; the launcher-owned EXE remains
a separate next-launch update.

Rationale: the creator wants to edit nearly all game behavior/content live,
including through AI or external editors, and see changes in the current world
without rebuilding or restarting. Stable revisions, explicit authority, and
last-good rollback make that loop observable and recoverable.

Evidence/context: exact user answers are preserved under `ctx-e6dbd9be56ca`;
parent architecture issue `issue-495b31431059`; related live-update issue
`issue-693dc91ad59b`. Permission scope remains explicitly open; no runtime proof
is claimed by this decision.

### 2026-12-13 — Lua mode files are discoverable and auditable live

Decision: the live-edit target includes adding, editing, and removing Luau mode
files while the game is running. Valid mode registrations update the live mode
catalog/menu and can be launched without a native build. Changes validate and
activate at a safe server tick; invalid additions or edits keep the last-good
revision, and removals safely unload callbacks and owned state. The change
history records operation type, normalized project-relative path, old/new
hashes, operation ID, observed UTC timestamp, persisted UTC timestamp, and text
line ranges for edits. A filesystem mtime is supplemental metadata, not proof
of the exact time an editor saved. Reuse project revision/history storage and
the event journal rather than adding a parallel store.

Rationale: current external Luau reconciliation only matches existing script
documents, while the native JSON mode registry checks already-loaded files;
neither provides the requested end-to-end live discovery, menu refresh, and
durable add/edit/remove trail. The creator needs a loop where adding a mode
file makes it available in the current session and its history remains
inspectable.

Evidence/context: user request recorded in `issue-495b31431059` discussion;
existing external-script path `src/luau/luau-script-host.cpp::checkExternalFiles`;
native mode registry `src/gamemode/gamemode.cpp::GamemodeRegistry::loadDirectory`
and `pollReload`. This is a desired contract, not an implementation or runtime
proof.
