# Luau world scripting (DRAFT)

Status: **DRAFT — target behavior contract.** Implementation status and measured
operational limits are tracked in the linked issue and evidence records.
Owner: scripting sandbox (new). Companions:
[world projects](../world-projects/world-projects.md) (packages and blobs),
[world overrides](../world-projects/world-overrides.md) (content authority),
[RPG mode](../gamemodes/rpg.md) (§Scripting intent),
[RPG vertical plan](../gamemodes/rpg-vertical-plan.md) (slice 7 gate),
[network event contract](../networking/network-event-contract.md).

## Purpose

Let creators use Luau as a readable game-authoring language over MiMITA's
visible, editable engine. A script can compose a full game or replace a mode,
from a trigger that opens a gate to a monster that calls for help, a personal
skybox, a physics-driven cannonball, or a new interaction loop. People can
inspect and fork the engine implementation behind an API, and use the same
scripts with the in-game editor, external editors, AI coding tools, and other
Creator Studio tools.

This spec defines script contexts, the common event/action surface, authority,
live-edit lifecycle, failure visibility, and evidence. The code editor is a
reusable surface; project files remain on disk and are shared with external
tools through one project identity and revision path. See the companion
[code editor spec](../creator-tools/code-editor.md).

## Scope / does not

Does:

- define server and client script contexts and their lifecycles;
- define the common event/action API and its capability manifest;
- define trigger volumes and fixed-tick event delivery;
- define load/validate/reload/disable behavior and failure isolation;
- define host-safety containment and failure behavior; measured operating
  envelopes live in implementation issues and evidence reports;
- define how a shared world's scripts are approved and pinned.
- define an isolated `editor` context for previewing and committing explicit,
  undoable project-edit transactions from Luau automation.
- support authoring full game rules and mode behavior by composing reusable
  engine capabilities;
- let creators inspect and fork the C++ implementation behind exposed APIs;
- use normalized game actions across keyboard/mouse, controller, mobile, NPC,
  and future input sources;
- expose common event-driven interactions to all actor and object kinds.

Does not:

- expose arbitrary C++ functions or enable authored gameplay scripts before
  the reviewed capability registry, authority, and host-safety contract are
  in place;
- allow network, filesystem, OS, process, environment, or secret access;
- let an unreviewed script call replace networking, collision, damage,
  movement, profile, anti-cheat, or anti-cheat-relevant authority;
- allow client scripts to grant themselves server state;
- grant untrusted client scripts host access, secrets, or authority over shared
  world state.

New C++ functions become callable through explicit, reviewed capability
registrations. Each registration generates its Luau binding, API docs, and
completion from the same declaration. The engine source remains inspectable,
editable, and forkable; an untrusted Luau call cannot execute arbitrary native
code or reflect over C++ symbols. Sub-second C++ source editing is a separate
hot-module program and a top priority after Luau; it is not part of the Luau v1
delivery.

## Spec as a magic wand

Desired behavior: a creator writes a small server script and a client
presentation script in a world project, wires a trigger volume, saves, and the
world plays the authored behavior for every player; a broken or hostile script
is reported and skipped, and the game still boots and the world still plays
without it. Engineering chooses the interpreter and isolation mechanism. If the
good events below are observed, no bad event escapes its defined failure path,
and the creator confirms the behavior, the spec is implemented.

## Common game-authoring surface

Scripts bind to world behavior through common event and action methods, not
special-case interfaces for humans, NPCs, monsters, objects, or input devices.
Events include touch/contact, enter/leave, interaction, normalized input,
damage, near miss, and world changes. A script can connect one event to one or
many actions, including spawn/remove, damage, knockback, environment changes,
UI notifications, sound, and authored behavior. Each action routes through the
single owner for physics, contact, combat, UI, audio, networking, or persistence.

Scripts live in their own project folder and declare their target kind,
selection rule, events, cadence, and capabilities. Bindings are many-to-many:
one script may bind to N matching kinds or instances, and one kind may run N
scripts. Creators may narrow a script to chosen instances. The runtime does not
clone a script onto each child it controls.

A script may run on every fixed tick, every N ticks, or only on events. A
creator loop such as `while true do wait(0.1) end` runs as a coroutine that
yields for the corresponding number of ticks (6 at 60 Hz). The editor shows
both seconds and ticks. A script that does not yield inside its per-tick budget
is interrupted and disabled loudly; it cannot stall the server.

Authored numeric values are preserved as written, including very large, very
small, negative, and expression-derived values. The engine does not silently
clamp a gameplay or physical value to an editor-selected range. Simulation
results follow the selected engine model, and diagnostics identify invalid or
non-finite values at their owner rather than substituting a different value.
Operational failures and measured machine-specific limits belong in evidence
and issue records; they do not redefine the authored target. Invalid or
non-finite results are contained at the affected entity or script: that body is
disabled, one event names the authored value and owner, the rest of the session
continues, and the creator can restore the baseline. The authored number is not
replaced with a clamped value.

Simulation-facing work uses game ticks as its stable ordering unit. Script
authors may express waits in ticks or seconds; the runtime maps seconds through
the active tick rate and makes the current server rate visible. Repeated work
can be scheduled by a creator-chosen pattern, while event reactions are
triggered by the source event and do not repeatedly scan for changes.

Saving a valid script activates it automatically at the next safe tick
boundary. A creator may select a stop/apply/restart flow when a mode needs one.
External saves, in-game saves, and AI edits use the same project event path and
activate the same source revision. The terminal is the primary authoring API;
editor controls and other tool interfaces call the same commands and return
the same result.

Engine capability documentation and completion are generated from the same
registry that dispatches calls. Each entry names its C++ owner, source location,
revision, context, inputs, outputs, and evidence event. The documentation
explains how an API works and what it can compose. Shared script packages
retain authorship and derivation links when copied, imported, forked, or
contributed to the public library.

Script errors are surfaced in both the code editor and in-game notification
area with source path, source hash, line, failure phase, and a suggested next
step. Runtime views include prints, warnings, script activity, network events,
and creator-selected values. The last valid script revision remains visible
and identifiable after a rejected revision.

The editor and runtime expose an in-game feedback/issue action that creates a
repo issue with project, script, revision, and diagnostics and notifies the
configured Discord/site channel. It is rate-limited and never includes secrets.

The server owns authoritative shared gameplay. Client scripts are sandboxed
and own local presentation. Shared state changes from server scripts flow
through the same validated operation path used by common game systems. The
sandbox is not the entire extensibility model: engine source is visible and
forkable, and creator-authored extensions must be reviewable and traceable.

Live project collaboration compares exact project and script hashes before
applying edits. A mismatch identifies the differing paths and hashes and
offers a fork/merge or version-selection path. Conflict policy, offline
content recovery, and world-specific voting/admin overrides are owned by the
project and distribution contracts and tracked by a separate specification or
issue; latency does not determine whose edit wins.

## Evidence contract

Bounded events (edge/1 Hz), common envelope.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `luau.script.loaded` | script passes validation and loads | `world_id`, `script_id`, `context` (`server`/`client`), `source_hash`, `api_version`, `capabilities` | script identity and capability are explicit |
| `luau.script.started` | script context begins running | `world_id`, `script_id`, `context`, `tick` | lifecycle is observable |
| `luau.trigger.fired` | trigger volume event on the server tick | `world_id`, `volume_id`, `script_id`, `event` (`touch`/`leave`/`interact`), `actor_id`, `tick` | gameplay triggers are server-owned |
| `luau.api.call` | sampled API use (1 Hz aggregate) | `world_id`, `script_id`, `api`, `calls`, `denied` | the exposed surface is what is used |
| `luau.script.reloaded` | new revision applied at boundary | `world_id`, `script_id`, `from_hash`, `to_hash`, `tick` | live edit without restart |
| `luau.script.stopped` | disabled/world unloaded | `world_id`, `script_id`, `reason`, `tick` | clean teardown |
| `luau.world.disabled` | world plays with scripts off | `world_id`, `script_count`, `reason` | scripts are never required to boot |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `luau.script.failed` | load/compile/runtime error | `world_id`, `script_id`, `context`, `phase`, `error`, `source_hash` | the script is skipped; world continues |
| `luau.api.denied` | call outside the capability manifest | `world_id`, `script_id`, `api`, `reason` | sandbox boundary held |
| `luau.tick.budget_exceeded` | script phase over its time budget | `world_id`, `script_id`, `ms`, `budget_ms`, `tick` | the tick was protected |
| `luau.memory.cap_exceeded` | script context over memory cap | `world_id`, `script_id`, `bytes`, `cap_bytes` | isolation held |
| `luau.script.hung` | no progress/return inside the timeout | `world_id`, `script_id`, `ms`, `tick` | the host stopped it |
| `luau.script.unapproved` | shared/untrusted script not approved | `world_id`, `script_id`, `source_hash` | download did not execute |
| `luau.authority.attempt` | script tried to write server-owned state | `world_id`, `script_id`, `field`, `reason` | **must never succeed** |
| `luau.client.state_write` | client script attempted authoritative state | `world_id`, `script_id`, `field` | **must never succeed** |

### Accuracy indicators

- Authority attempts and client writes never succeed.
- Event delivery and script activation are deterministic at declared tick boundaries.
- Execution cost, memory use, and trigger evaluation are measured and reported to the implementation issue; measured values do not cap authored gameplay values.
- The game and world remain usable when a script fails or is removed.

## Terms

- **Script**: one authored file with a manifest entry and a stable `script_id`.
- **Context**: `server` (authoritative, fixed tick), `client` (presentation),
  or `editor` (selected-project transactions only).
- **Capability manifest**: the explicit list of APIs a script may call.
- **Trigger volume**: an authored world volume that fires touch/leave/interact.
- **Op**: a queued, validated server mutation requested by a script.
- **Sandbox host**: an isolated interpreter with host-safety containment and observable failure behavior.

## Design

### Embedding and lifecycle

- Initial integration target: upstream Luau release `0.748`, built into MiMITA
  from source rather than downloaded at runtime. The immutable, signed tag
  resolves to commit
  `3d91c9d5c280c95bfc4be63aac46012cf861d394` (`git ls-remote` verified
  2026-12-04). Treat that full commit as the pinned interpreter source.
- Upstream uses the MIT license and requests user-facing product attribution.
  Carry the license and attribution with the dependency before redistribution.
- The VM supports the required C API and sandbox helpers. The embedder must
  freeze shared globals/builtins, isolate each script environment, contain
  unsafe execution, and make failure visible; relying on language defaults
  alone is not sufficient.
- Initially disable native code generation for authored scripts. Establish
  correctness, authority, memory, interruption, reload, and performance proof
  before considering an additional execution backend.
- On world load: read script manifests from the pinned project version, verify
  content hashes, validate source, create one sandbox per context, load in a
  deterministic order (manifest order), and run `onWorldLoad` if defined.
- On live edit: validate the new revision, then swap at a fixed-tick boundary;
  the old sandbox is destroyed after its current call returns.
- On unload/disable: call `onWorldUnload` while preserving host safety, then
  destroy the script context.
- A script that fails validation or threatens host safety is contained and
  reported; the world still loads. Scripts are never a boot dependency.

### Same-PID game-generation state transfer

- A Luau VM, allocator callback, closure, userdata, or C++ object belongs to one
  game-DLL generation. Destroy the old VM before that generation unloads; never
  retain its pointer or return address in the candidate or resident process.
- Before a game-generation swap commits, export only explicitly persistent,
  bounded script data, keyed by stable `script_id` and declared state schema.
  The candidate validates and imports that data before the old generation is
  shut down. Runtime state must not contain native pointers, arbitrary paths,
  or unvalidated bytecode. Recreate VM objects and closures from the pinned
  script sources in the candidate generation.
- Export or import failure rejects the candidate and keeps the old generation,
  VM, project revision, and active session usable in the same PID. On success,
  the old generation closes its VM before unload, and the candidate reports the
  restored script/revision identity. One generation may never call into the
  previous generation to retain state.
- State-transfer events are edge-based. Good events are
  `luau.runtime.state.exported` and `luau.runtime.state.restored`, carrying
  `pid`, `old_generation`, `new_generation`, `world_id`, `script_count`,
  `state_schema`, `state_bytes`, and `state_hash`. Bad events are
  `luau.runtime.state.export_failed` and
  `luau.runtime.state.restore_rejected`, carrying `pid`, both generations,
  `world_id`, `script_id` when known, `reason`, and `old_generation_active`.
- Acceptance sets a persistent counter in a running script, activates a new
  game generation, and observes the same counter and world in the same PID.
  Then corrupt or mismatch the transfer schema and verify the candidate is
  rejected, the old VM remains active, and no callback reaches an unloaded
  generation.

Source audit (2026-12-04): `GameModuleV1` declares optional `export_state` and
`import_state` callbacks in `src/host/abi/game-host-abi.h`, but a recursive
source search found no dispatch of either callback. `HostRuntime::activateReady`
in `src/host/host-runtime.cpp` calls the old generation's `quiesce` and
`shutdown`, then commits the candidate without checking the quiesce result or
transferring state. This host path must be aligned with the existing hot-reload
state-migration contract before same-PID state-preserving creator edits can be
claimed. It is tracked by `creator-studio-live-state-handoff`, after the
`creator-studio-luau-p0` dependency/harness task.

### Editor automation context

The in-game code editor may run approved automation against one explicitly
selected world-project revision. This is a separate `editor` context, never the
authoritative server or player client context. It receives a capability list
limited to selected project objects and operations such as create/update/delete
project data, place/move/rename a world object, and add/update script metadata.
Each call produces a proposed operation; the host validates the complete batch,
shows a preview, and commits all operations as one atomic undoable transaction.
Failure or a budget cap commits zero operations.

Editor scripts have no gameplay actor, filesystem path, network, OS, process,
account, secret, or profile capability. The project is serialized through the
existing `WorldProjectStore`; the editor context cannot open arbitrary files.
The editor context cannot call a C++ function by symbol/name. Every Luau API is
a versioned registry entry that dispatches to an existing owning subsystem or
is rejected. Completion/documentation and runtime validation use that same
registry. Missing generic behavior can receive a narrow binding after owner
review; no alternate gameplay implementation is introduced.

Additional bounded events:

| Event | When | Required fields | Proves |
|---|---|---|---|
| `luau.editor.started` | An automation script runs on a selected project revision | `world_id`, `script_id`, `project_revision`, `source_hash`, `capabilities` | Editor automation is scoped and identified |
| `luau.editor.transaction.previewed` | The host validates an operation batch | `world_id`, `script_id`, `transaction_id`, `operation_count`, `base_revision`, `result` | The user can inspect the exact proposed change |
| `luau.editor.transaction.applied` | The full approved transaction commits | `world_id`, `script_id`, `transaction_id`, `from_revision`, `to_revision`, `operation_count`, `undoable` | A committed edit is atomic and reversible |
| `luau.editor.transaction.rolled_back` | A transaction fails before commit or is undone | `world_id`, `script_id`, `transaction_id`, `reason`, `operations_committed` | No partial batch remains |

Editor-specific bad events include `luau.editor.capability.denied` for a
request outside the editor manifest and `luau.editor.scope.denied` when an
operation targets an unselected project or object. Both include `world_id`,
`script_id`, `api`, and `reason`; a denial changes no project data.

### Fast authoring and capability registry

The C++ game owns simulation and exposes capabilities to Luau through explicit,
reviewed registrations. A registration names one operation, its C++ owner and
source revision, context (`editor`, `server`, or `client`), API version,
capability, input/output schema, host-safety behavior, and evidence event.
Registration generates the Luau binding, API documentation, and editor
completion from that one declaration. Script code cannot reflect over C++
symbols, inspect engine memory, or expose a function by name alone. Each
registered call dispatches through its existing owner; bindings do not
reimplement movement, navigation, collision, damage, weapon authority,
inventory, or persistence.

NPC scripts express policy and orchestration: react to events such as target
spotted, attacked, or goal completed; select from validated actions and stable
IDs; and request work from the shared NPC/navigation/combat owners. JSON
continues to hold easily tuned values such as ranges, cooldowns, and weights.
Lua must not add a second owner for values or formulas already owned by C++ or
JSON. The script scheduler uses event delivery and bounded decision phases;
scripts do not poll every frame or run an unbounded loop.

For RPG projects, the same registry composes actor and encounter content. A
project may describe a primitive or imported rig, stable part IDs and material
references, origin and attachment transforms, animation clips, sound markers,
weapon/effect references, spawn-volume rules, and event-driven behavior. The
in-game Map, Model/Texture, Monster, and Animation editors manipulate those
same versioned project assets; their preview, per-tick animation stepping,
camera orbit, keyframe interpolation, mesh painting, and drag transforms must
round-trip through the same content representation.

Content scripts select and connect these definitions; numeric tuning such as
health, speed, spawn intervals, caps, and damage remains in project-owned JSON
where the current owner defines it. A script can request a spawn or attack,
but the existing authoritative spawn/combat owners decide whether it is valid
and apply it. Profile rewards, inventory, damage, collision, and fixed-tick
simulation never become client-owned because the content was written in Lua.
If a desired operation has no registered API, implement it once in its existing
C++ owner, review its authority and performance budget, and register that
operation. Combining existing registered capabilities must not require a DLL
build or a new C++ edit for each monster, weapon, or effect.

Each content package is validated as a whole before Play Test or sharing:
manifest and API versions, stable IDs, rig/clip bindings, weapon and effect
references, sounds/models/textures, script capabilities, and project-relative
paths must all resolve. A compatibility failure identifies the exact content
and dependency and leaves the previous valid project revision usable. Built-in
templates and community packages use the same compatibility checks.

RPG acceptance uses the existing monster-authoring and project event contracts:
one valid project revision resolves all of its rig/clip/weapon/effect/sound and
spawn references together; one invalid dependency rejects the candidate as a
whole; every accepted spawn, attack, and reward still produces evidence from
its authoritative owner. Run compatibility checks against the built-in
templates and community additions supported by the declared API version. A
package test pass proves compatibility for that version pair only; it does not
prove balance, visual quality, multiplayer scale, or the machine-specific operating envelope.

Weapon and special-effect authoring follows the same boundary. Scripts may
compose registered weapon actions and existing effect/recipe IDs through their
owning registries. They do not create arbitrary render, collision, or damage
code. Adding a new C++ capability requires a normal C++ build once; subsequent
script-only edits use the already-built registry and require no C++/DLL build.
Luau still compiles changed source to bytecode before it can run.

Saving a project `.luau` file inside MiMITA or in an external editor queues an
OS file-change event. After the write is stable, the host validates the path,
source, manifest, capabilities, and project revision, then compiles a candidate
without running compilation on the fixed gameplay tick. A successful candidate
is activated at the next declared safe boundary; a failed candidate leaves the
last good script active. The primary trigger is event-driven. A bounded
reconciliation scan can recover missed file events but is not the normal
reload loop. Record save-to-activation latency, compile time, script-phase
time, and memory separately.

A reload is per script. Scripts are keyed by `script_id`; unchanged scripts
keep their VM, coroutine, callbacks, and memory across the swap, only added or
changed scripts compile and restart, and removed scripts stop at the safe
boundary. A rejected candidate leaves every active script and the canonical
working store untouched.

Required evidence: `luau.script.reloaded` or
`code_editor.live_reload.applied` identifies old/new source hash, script,
project revision, activation boundary, and measured save-to-activation
latency. Syntax, stale revision, denied API, and budget failures emit their
existing bad events and preserve the active hash. API documentation and
completion derive from this same registry.

### R-LUAU-EDIT-01 — Registered APIs and safe live script edits

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | creator scripts and live edit | `luau-scripting`; `LuauRuntime::execute`, `WorldProjectStore` | - | 2026-12-08 |

Only versioned capability-registry operations reach C++ owners. A source save
triggers validation and bytecode compilation; a valid revision activates at its
declared boundary and an invalid one leaves the prior hash active. NPC scripts
express bounded decisions through existing actor/navigation/action owners and
must not add per-frame polling.

Numbers: authored gameplay and physical values reach their owners without
arbitrary editor or script-layer clamping. Safe-boundary activation uses the
active server tick. Measured source-to-active latency, execution cost, memory
use, and host-safety limits are recorded in implementation issues, not as
authoring-value limits in this contract.

Good events: `code_editor.external_change.detected`,
`code_editor.live_reload.applied`, `luau.script.reloaded`, and sampled
`luau.api.call` report the source hashes, capability, and activation boundary.
Bad events: `code_editor.live_reload.rejected`, `luau.api.denied`,
`luau.tick.budget_exceeded`, or `luau.authority.attempt`; each preserves the
prior active script and authoritative state.

Falsifier: a script can call an unregistered function, writes protected state,
silently changes an authored value, or a valid revision fails to activate at its
safe boundary without a visible failure reason.

### Server context

Runs inside a dedicated **script phase** on the authoritative fixed tick, after
gameplay owners have produced their state and before replication. Scripts queue
**ops**; the host validates and applies them at the same tick boundary in a
deterministic order. A script may never mutate a container the gameplay owners
are iterating.

Exposed server API (capability-scoped, all validated):

| API | Purpose | Authority |
|---|---|---|
| `world.get_time`, `world.get_weather` | read authored world clock and weather state | read-only |
| `world.find_actors(filter)`, `world.get_actor(id)` | owner-backed actor queries | read-only; query operating envelope is tracked by the implementation issue |
| `actor.apply_damage(target, amount, source)` | damage through the shared damage owner | authorized; authored amount is not silently clamped |
| `actor.heal`, `actor.set_speed_multiplier` (whitelist) | actor changes through shared owners | authorized; authored values are not silently clamped |
| `entity.spawn(definition, transform)`, `entity.remove(id)` | world entities via the physical/entity owner | owner-authorized; authored physical values are not silently clamped |
| `world.spawn_part(spec)`, `world.remove_part(id)`, `part.set_physics(id, props)` | runtime part through the physical/entity owner | server-authoritative; raw density/friction/restitution/damping/gravity; entity-level containment |
| `actor.play_action(actor, action_id, phase)` | request an authored action/phase | server-owned action evaluator, validates ids |
| `actor.set_phase_tint(actor, phase, material_or_color)` | presentation tint of a phase | visual only, never damage |
| `trigger.on(event, fn)` | receive volume events | registration only |
| `trigger.add(spec)` / `trigger.on_touch(fn)` / `trigger.on_leave(fn)` | script-owned fixed-tick trigger volumes; optional `block`/`block_id` + block-local `offset` binds position, size and orientation to the authoritative authored block owner, tracks move/resize, emits `luau.trigger.binding.*` on missing/deleted/restored blocks, and removes owned triggers on script reload/removal/failure | server-only, capability-scoped; actors are tested at their authoritative position inside the oriented box |
| `world.get_block(id)` / `world.set_block(id, changes)` | read/update runtime authored-block state by stable ID (`color`, `opacity`, `visible`, `enabled`, `collision`, `material`, `position`, `size`, `rotation`) | server-authoritative overlay through `MapConfigRegistry` and the existing map config snapshot replication; validated atomically (invalid IDs, unknown/out-of-range properties, client context and undeclared capability reject without partial changes). Authored base is restored on script stop/reload/failure/removal so runtime presentation never persists into the map document |
| `profile.grant(player, item, qty)` | profile transaction | server-authorized op, idempotent |
| `world.give_item`, `world.set_flag` | world-scoped state | bounded, persisted with world |
| `npc.request_goal(actor, goal)` | provide the NPC's current authored destination to the shared navigation mechanism | server-only, target must belong to the loaded world; goal is bounded (`duration_seconds` in (0, 600]); Luau owns destination commitment, route choice, route variation, and replan timing; native navigation computes bounded reachable route facts and executes the selected movement. One `luau.world.npc_goal` row per accepted actor carries `decision_id`, `actor`, `source_hash`, `kind`, goal position, `tolerance`, `ticks`; they join to `npc.goal-changed` (`goal_decision`, `goal_script_hash`, `goal_source`, `goal_pos`) and `npc.goal.outcome` (`reached`/`expired`/`superseded`/`cleared`/`preempted`). Malformed or unknown-actor requests emit `luau.world.npc_goal.rejected` with `reason_code` and change nothing |
| `npc.set_move_input(actor, input)` | provide bounded raw movement input (`x`,`y`,`jump`,`dash`,`down_dash`,`sprint`,`crouch`,`duration_seconds` in (0, 30]) for a living NPC; while active the script owns the shared movement kernel input and native behavior presets/navigation policy do not choose movement; shared physics, collision and ability legality execute | server-only; direction finite and clamped to unit length; one `luau.world.npc_move_input` row per accepted actor with `decision_id`, `actor`, `source_hash`, input fields, `ticks`, `tick`; native reports `npc.move-input.applied` and one-shot `npc.move-input.outcome` (`replaced`/`expired`/`cleared`) with `path_distance_units`/`net_displacement_units`; malformed/unknown requests emit `luau.world.npc_move_input.rejected` |
| `npc.clear_move_input(actor)` | clear script movement input; native movement policy resumes next tick | server-only; emits `luau.world.npc_move_input_cleared` and per-decision `npc.move-input.outcome` `cleared` |
| `inventory.combine(player, recipe_id, ingredient_counts, event_id)` | validate a configured recipe and atomically consume ingredients/create the result through the existing RPG profile owner | server-authorized, bounded ingredient counts, idempotent event ID; requires an owner extension if no existing transaction supports it |
| `profile.grant_currency(player, amount, event_id)` | reward money for an accepted authored order through one idempotent profile transaction | server-only, bounded amount, duplicate event ID applies once |
| `actor.say(actor, text, voice_preset_id)` | submit sanitized authored dialogue to the common actor-chat owner; optional preset uses the voice-generation owner | server-only, phrase/preset validated, rate-limited, fixed-tick call queues work rather than synthesizing audio |
| `ui.notify(player, text)` | presentation hint | text-sanitized; host-safety behavior is issue-owned |
| `log.info(fmt, ...)` | diagnostics | categorized and observable |

Everything else (network, filesystem, OS, environment, sockets, process,
arbitrary memory, reflection into the engine) is denied and reported.

The listed capabilities are examples of the shared composition surface, not a
limit on what creators can author. Native path search may compute reachable
route candidates and their cost/geometry as a bounded mechanism, but the NPC
Luau policy chooses the destination, candidate route, traversal technique,
commitment, and replan timing. `npc.request_goal` carries that authored goal to
the existing navigation executor; it must not install a competing C++ route
policy. The two profile operations must use the same
server-authoritative profile transaction and order idempotency; `actor.say`
binds the actor-chat and optional TTS owners. No capability may modify profile,
navigation, or actor-chat implementation state directly. If an owner cannot
currently perform an operation, add the narrow generic operation to that owner
and expose only its validated request shape to Luau.

### Physics parts and deformation

`world.spawn_part(spec)` and `world.remove_part(id)` create and remove runtime
parts through the physical-entity owner. Shapes are box, sphere, cylinder,
cone, wedge (the watertight triangle primitive), and profile. The spec carries
raw density (mass derives from it), friction, restitution, linear/angular
damping, gravity scale, collision, and anchored/kinematic. Presets are authored
values, not limits; negative and extremely large values reach the owner
unchanged. Deformation is off by default and enabled per project or mode; when
enabled it reuses the impact/destructible geometry. Spawn, remove, and physics
are server-authoritative; clients may predict presentation and reconcile
through the networking owner. A non-finite or destabilizing body is contained at
the entity (disabled plus one event) while the session continues.

Touch/contact on authored or runtime parts uses the same `on_touch` path as
volumes; the server evaluates contact on the fixed tick with no per-frame scene
scan.

### Client context

Runs on the client's presentation tick; may read replicated state and change
only local presentation: skybox/fog, local VFX, local UI, camera hints, local
audio. It may not damage, move, spawn replicated entities, write profile, or
change authority state. A client may predict a local action using the shared
input/action representation, then reconcile with the server-authoritative
result through the existing networking owner. A client script cannot ask the
server to trust a value; requests go through the same validated server ops as
a player action.

### Trigger volumes and ordering

- Volumes are authored in the map/world with a stable id and bounds; the server
  evaluates them on the fixed tick using the existing contact/query paths (no
  per-frame scene scan added).
- `onTouch(actor_id)` fires on entry and `onLeave(actor_id)` on exit, once per
  edge; `onInteract(player)` reuses the shared interact action.
- Events are delivered in tick order; duplicate delivery for the same edge is a
  defect.
- Ops from all scripts are ordered by (script load order, call order) and applied
  after the script phase, never interleaved with gameplay iteration.

### Permissions and sharing

- Local projects may run with a host-only approval for their own scripts.
- Shared/downloaded worlds run scripts only after an explicit approval of the
  pinned `source_hash` set, surfaced before joining; declined or unknown scripts
  are `unapproved` and the world runs with `world.disabled` behavior.
- A script's capability manifest is part of its identity; a revision that adds a
  capability requires re-approval.
- No script may read secrets, tokens, or files outside its project's
  content-addressed data.
- Reusable scripts, models, sounds, and other assets are world-project
  dependencies with provenance; the public library is that dependency surface,
  not a separate package format.

### Budgets and failure isolation

The scripting host isolates code from operating-system resources, secrets,
processes, sockets, and other scripts' private state. It can interrupt and
contain a script that threatens host or simulation safety, report the source
and reason, and keep unrelated scripts and the world usable. These are
host-safety requirements, not numeric authoring limits.

Gameplay and physical values are not clamped by a default range. The owner
receives the authored value and either applies it according to its simulation
model or reports an explicit failure; it never silently substitutes another
value. Measured CPU, memory, instruction, call-rate, and latency operating
envelopes, including safety trip points, are maintained in implementation
issues and evidence reports rather than as fixed product budgets in this spec.
The host schedules and balances script work so creators do not feel a fixed
user-facing limit; a bad body is contained at the entity (disabled, one event,
baseline restore) rather than crashing the session.

## Ordering / authority / ownership

| Concern | Owner |
|---|---|
| interpreter build, host isolation, and failure containment | scripting host (this spec) |
| world/package identity and hashes | world projects |
| damage/health | combat owner (script calls the shared API) |
| entities and physics | entity/physical owners |
| profile/economy | data-saving/rpg profile owner |
| replication | networking owner; scripts never send raw packets |
| approval/signing UX | distribution + moderation |
| editor context, preview, transaction, undo | code editor and world-project owners |

## Failure modes

- Compile/load error: skip script, one `script.failed`, continue.
- Runtime error in a callback: abort that call, report, keep the script for
  later calls only if the error is recoverable; otherwise disable it.
- A host-safety failure: interrupt and isolate the affected script, report the
  source and reason, and preserve the world and unrelated scripts.
- Authority attempt: denied, reported, never applied; repeated attempts may
  disable the script.
- Unapproved shared script: never executed; world loads without it.
- Interpreter unavailable/ABI mismatch: `world.disabled`, world still plays.

## Performance and operational evidence

Record script-phase duration and distribution, per-script CPU and memory use,
trigger evaluation cost, and effects on tick/frame/network behavior. Aggregate
measurements at the runtime's diagnostic cadence and attach the resulting
operating envelope to its implementation issue. Script-driven changes travel
through the existing entity/actor replication owner.

## Acceptance

1. A server script opens a gate when a player enters a trigger volume; every
   client sees the gate, and `luau.trigger.fired` + `luau.api.call` prove the
   server path.
2. A client script changes only the local skybox; it cannot change another
   client's state or server authority.
3. A hostile corpus (network, file, profile write, infinite loop, 1 GB alloc,
   forged authority field) produces only the defined bad events, and the world
   keeps playing.
4. Remove all scripts or corrupt one: the world boots and plays, with
   `luau.world.disabled` or `script.failed`, never a boot failure.
5. A shared world's script revision that adds a capability requires re-approval;
   an unapproved world never executes it.
6. Human acceptance of the authored behavior and the approval UI is recorded
   separately.
7. In the code editor, run an automation script against one selected world
   project, preview an edit batch, commit it, and undo/redo it. Verify a
   deliberately failing batch leaves the project hash and revision unchanged.
8. Attempt to use editor automation on an unselected project and to access a
   path, network, process, or profile API; verify denial and no data change.
9. One script bound to the goblin kind changes every goblin on live save; a
   second script bound to the same kind composes without cloning.
10. A touch part spawns a raw-density part with editable friction and
    restitution; a bad value disables only that body and the session continues.
11. A runtime error repeats in-game and in the editor with file and line; the
    last valid revision stays active.
12. An external file edit activates at the next safe tick.

## Implementation evidence and measured operating limits

The linked implementation issue owns build/runtime status, sandbox validation results, and measured CPU, memory, instruction, call-rate, and latency envelopes. These records do not redefine the desired behavior or clamp authored gameplay values. Project and profile state remain owned by their existing systems.

## v1 implementation contract (2026-12-10)

This section records the concrete first implementation that realizes the target
above. It does not reduce the target.

- **Script documents.** A project script is a project-relative `.luau` file whose
  manifest entry carries `script_id`, `context` (`server`/`client`), `kind`
  (`world` or `editor_automation`), `api_version`, and `capabilities`. The
  readable source may declare a binding selector with a leading
  `-- @bind <selector>` line (`world`, `npc`, `npc:<match>`, `player`,
  `object:<stable-id>`); the selector resolves to stable object identity, never
  to a folder position. The manifest kind stays the schema-valid world/editor
  pair so existing project revisions remain readable.
- **Registry.** Every callable entry is declared once. Schema v2
  (`config/luau/capabilities.json`, `schema_version: 2`) carries `name`,
  `namespace`, `kind` (`lua`/`console`/`native`), `version`, `context` and
  `contexts`, `capability` and `permission`, structured `args`
  (`name`/`type`/`required`/`default`/`description`), `result`/`returns`,
  `source_location`, `owner`, `description`, `authority`, `failure`,
  `side_effects`, `reversibility`, `persistent_state`, exact `emitted_events`,
  `example`, `remote_safe`, and `proof_event` compatibility metadata. The
  runtime registry loads this declaration, merges live `ConsoleCommand` and
  native adapter registrations into the same discovery view, validates every
  Lua entry against the installed bindings in both directions, and refuses any
  unregistered or non-declared call with `luau.api.denied` and
  `creative.capability.denied`. `devscripts/luau-api-docs.py` validates schema,
  duplicate names, owner/source existence, source event literals, remote-safe
  read-only policy, Lua binding coverage and generated reference/stub freshness;
  `--check` is the CI entry point. The generated reference
  (`docs/specs/mods/luau-api-reference.md`) and completion stub
  (`config/luau/mimita-api.luau`) must be regenerated in the same change as any
  registry edit.
- **Lifecycle.** On authoritative session start the host reads the current
  project's working scripts, verifies hashes, compiles each candidate, and loads
  in manifest order. A failed candidate is skipped or, for a reload, leaves the
  previous script active. `onWorldLoad` runs on load and `onWorldUnload` on stop.
  A world with no scripts still plays.
- **Scheduler.** The server script phase runs at the end of the authoritative
  world step, before replication. Scripts register `on_tick`/`on_interact`/
  `on_attack` callbacks or run a coroutine; `wait(seconds)` yields a whole number
  of 60 Hz ticks. The phase has a wall budget and per-call safepoints; exceeding
  either emits `luau.tick.budget_exceeded` and disables only that script.
- **Ops.** API calls execute in script call order inside the script phase and
  dispatch to the existing engine owner. No script writes a gameplay container
  that the gameplay owners are iterating.
- **Diagnostics.** The chunk name is the project-relative script path, so
  compile and runtime messages carry `path:line`. The terminal and the editor
  output pane show the same message plus `script_id`, `source_hash`, and phase.
- **External edits.** A bounded reconciliation scan (100 ms) over
  `working/scripts/*.luau` adopts a newly added file or a changed file before it
  reaches the store; a valid file updates the working copy and activates at the
  next tick, an invalid file emits the rejection events and leaves the last-good
  script active. A new file must declare a non-empty `-- @capabilities` header;
  a header-registered file must keep it. Removing a file the server previously
  observed removes its manifest entry, stops the script, and removes parts it
  owned. A script may also declare `-- @disaster` to register a selectable
  disaster definition (see `disaster-luau-packages.md`). Script edits never
  rebuild C++.
- **Measurement.** `reload_latency_ms` is detection-to-activation;
  `since_reload_ms` on the first behavior event after activation is
  activation-to-first-effect. Both are reported with run, generation, and
  source hash.
- **Capability growth for the RPG proof.** The first generic capabilities are
  `profile.get/save/load` (read/queue the existing store), `profile.grant`
  (audited reward grant), `reward.on_kill`/`get_share`, `shop.offers`/`purchase`,
  `combat.on_hit`, `effect.spawn`, `ui.damage_number`, `camera.shake`,
  `actor.spawn/remove/heal`, `npc.set_behavior`/`set_loadout`,
  `interaction.add`/`on_activate`, `trigger.add`/`on_touch`/`on_leave`,
  `environment.set`, and `world.set_spawn`/`return_to_spawn`. Each is declared
  once in `config/luau/capabilities.json`, implemented by its existing C++
  owner, and proven by the owning event. Status: implemented and runtime-proven
  on generation 1191 (runs `20261210_190143` and `20261210_190516`); the
  creator still authors the RPG world content. The full map and status are in
  [luau-rpg-capability-gap.md](luau-rpg-capability-gap.md).

Decision log (2026-12-10, issue `issue-5534074d9309`): implement the reviewed
registry, fixed-tick server phase, client presentation context, group selector,
readable project scripts, and bounded live reload as one vertical slice so the
gravity-gun world and the existing-mode NPC script use the same API. Event-driven
`ReadDirectoryChangesW` watching is a follow-up; the bounded scan is the
reconciliation fallback named above.

Decision log (2026-12-13, issue `issue-fc2dadbf5bd3`, context
`ctx-04c430210a6e`): the reconciliation scan also adopts new files and deletions.
A new external file must declare `-- @capabilities`; a header-registered file
must keep the header on later edits. Missing or empty is rejected with
`code_editor.external_file.rejected` and the last-good hash stays active. This
gives default-deny for authored files without changing the legacy manifest
semantics where an empty list means unrestricted. Part ownership is tracked per
script and leftovers are removed on stop/unregister/delete
(`luau.script.cleanup`).

### Discoverable capability registry (C02, issue-0e45626f7eda, 2026-12-15)

- **One registry, one metadata contract.** Console commands, Lua bindings and
  native adapter capabilities share `CapabilityRegistry` metadata and discovery.
  `functions list [filter]` filters name/namespace/kind/source/description;
  `functions describe <name>` prints source, owner, description, contexts,
  permission, remote-safe, arguments with types/defaults, returns, side effects,
  reversibility, persistent-state flag, exact emitted events and example.
  `functions validate` prints PASS/FAIL with entry counts and issues.
- **Execution.** `functions call <name> [args...]` dispatches a console command
  or a registered Lua capability through the same sandbox/API dispatcher (server
  authority checks still apply) and emits `creative.capability.called` or
  `creative.capability.denied`. Lua scripts query the same registry with
  `mimita.functions.list(filter?, options?)`,
  `mimita.functions.describe(name, options?)` and
  `mimita.functions.call(name, ...)`; options accept `remote`, `principal`,
  `permissions` for remote-safe filtered discovery. `functions call` refuses a
  Lua capability absent from the caller's declared manifest and never bypasses
  the target binding's own capability/authority checks.
- **Permissions and remote-safe discovery.** Local console uses `*`. Lua scripts
  use their declared capability manifest. Remote discovery/calling
  (`functions remote <principal> <permissions> [filter]` and
  `functions remote_call <principal> <permissions> <name> [args...]`, or Lua
  options with `remote=true`) returns only entries whose `remote_safe` flag is
  true and whose permission is granted. Remote-safe entries must be read-only
  and non-persistent; private console commands, mutating gameplay capabilities,
  and native/OS/filesystem namespaces are never remote-safe. Attempts to call a
  non-remote-safe or unpermitted capability emit both
  `creative.capability.denied` and `luau.api.denied` with
  `principal_id`/`capability`/`context`/`reason_code`/`required_capability`, and
  cause no side effect.
- **Events.** `creative.capability.described` is emitted on describe/list
  queries with exact metadata fields and `registry_version`; remote list emits
  one bounded descriptor per allowed entry so absence of a non-remote-safe entry
  is independently observable. `creative.capability.called` carries
  `capability`, `principal_id`, `context`, `args_digest`, `result=ok`,
  `duration_ms`, `tick`, `call_id`; `luau.api.call` is emitted on first use and
  aggregated at most once per second per script/capability with `api`, `calls`,
  `denied` (fixing the previously declared-but-unemitted proof event).
  `luau.api.denied` and `creative.capability.denied` fire on manifest,
  context/authority, unknown-capability, permission and remote-safe denials.
- **No native/OS/file escape.** The registry schema rejects forbidden native/OS/
  filesystem namespaces/names, the sandbox still strips
  `io/os/package/debug/require/dofile/loadfile`, and no unrestricted native
  function or file primitive is registered.
- **Runtime proof.** `devscripts/scenarios/capability_registry_v1.json` covers
  console validate/list/describe/call/remote/remote_call and the
  `capability-probe` demo Lua script (functions list/describe/call, remote
  filtering, denied permission and denied remote-safe call with no
  `luau.world.part_spawned` side effect). Offline regression/mutation checks:
  `devscripts/quality/test_capability_registry.py`.

### Sandbox capabilities: items, weapons, grab, prompts, remote project (2026-12-10)

This section is the contract for the "grav gun sandbox" product loop that
follows the proven slices 1-4 above. Each capability is a reviewed registry
entry dispatched to its existing native owner; no capability creates a second
inventory, weapon, movement, damage, prompt, or script-distribution owner.
World deformation stays deferred (item 6 of the handoff) and needs its own
spec/train.

Status (2026-12-11): slices 1-2 runtime-proven on generation 1196 (run
`20261211_005955`), slices 3-5 on generation 1200 (runs `20261211_031819`,
`20261211_030041`). Gaps carried openly: thrown-actor landing damage,
weapon rejoin survival, 256 KiB snapshot wire cap, approval UX.

| Slice | Capability (server unless noted) | Native owner (reuse map) | Proof event |
|---|---|---|---|
| 1 items | `entity.spawn_item(spec)`, `entity.remove_item(instance)`, `item.pickup(player, instance)`, `item.drop(player, item_id, opts)`, `profile.has_item(player, item)`, `profile.items(player)` | `src/network/server-rpg-drops.cpp` (`serverRpgDropItem` + spawn/pickup extensions in the same file), `RpgProfileStore::addSessionItem/removeSessionItem`, `PhysicalEntitySystem` | `luau.item.spawned`, `luau.item.pickup`, `luau.item.dropped`, `rpg.item.picked_up` / `rpg.item.dropped` |
| 2 weapons | `player.grant_weapon(player, weapon_id, opts)`, `player.equip_weapon(player, weapon_id)`, `player.unequip_weapon(player)`, `player.weapon_state(player)` | `ServerPlayer.weaponRuntimes` + `ownedWeaponIds` + `equippedWeaponId` (`src/network/server.h`), init mirror of `server-players.cpp` spawn init and `server-attack.cpp` lazy grant, `initialReserveAmmoForDefinition` (`src/combat/weapon-runtime`), `serverCommunityWeaponAllowed` | `luau.player.weapon_grant`, `luau.player.weapon_equip`, then native `weapon.action.start` / `server.damage.applied` |
| 3 grab | `actor.grab(player, actor_id, opts)`, `actor.release(player, opts)`, `actor.throw(player, speed)`; `part.release` also releases an actor hold | `ConstraintSystem` spring for parts (existing `part.grab`); new host-owned `HeldActor` pin in the server script phase for actors; native body-contact damage for parts | `luau.actor.grabbed`, `luau.actor.hold`, `luau.actor.released`, `luau.actor.thrown`, `impact.body_contact.applied` (parts) |
| 4 prompts | server `interaction.add` targets replicated to clients (packet kind 2 below); client registers presentation-only `InteractionSystem` targets | `src/interaction/interaction-system.*` (prompt draw/selection), existing shared interact input bit (F), server `luau.interaction.activate` | client `interaction.prompt.shown` (owner `luau-remote`), server `luau.interaction.activate` |
| 5 remote project | server `--luau-project <id>` launch arg pins the server project; chunked reliable snapshot (packet kind 1) distributes **client-context scripts only**; `LuauScriptHost::applyRemoteClientProject` validates and reloads | map-config snapshot chunking/reliable queue pattern (`serverSendMapConfigSnapshotToPlayer`), `WorldProjectStore::readWorkingScripts`, host `reloadRuntime` | `luau.remote_project.sent` / `.received`, client `luau.script.loaded`, then `luau.effect.spawn` etc. |

#### R-LUAU-ITEM-01 — one copy moves between profile and world entity

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Luau-created/dropped world items | `server-rpg-drops.cpp`; profile store | - | 2026-12-10 |

A world item is exactly one authoritative copy: either in the server session
profile inventory or in one physical world entity owned by the drops owner,
never both and never neither (except despawn expiry, which is logged).
`item.pickup` atomically removes the entity and adds one inventory copy;
a second pickup of the same instance is rejected (`already-picked` /
`not-found`) and charges nothing. `item.drop` removes one inventory copy and
spawns the entity; an unowned drop leaves the profile unchanged. Walk-over
pickup (existing drops tick), interact/click pickup (script raycast or
interaction callback calling `item.pickup`), and Backspace drop (existing
client HUD `item_drop` server command) are three triggers into the same
transaction, not three owners.

Numbers: pickup radius and delay come from the drops owner constants
(1.6 m / 250 ms walk-over); explicit `item.pickup` is script-gated and
still requires a live player, a live entity, and a loaded profile.
Lifetime defaults to the owner's 60 s despawn; a script may set
`lifetime_seconds`. Positions/distances are metres.

Good events: `luau.item.spawned` (instance, network id, item, position),
`luau.item.pickup`, `rpg.item.picked_up`, `luau.item.dropped`.
Bad events: `luau.item.pickup.rejected` with reason; pickup that leaves the
entity spawned; drop that removes inventory without a world entity.
Falsifier: inventory count changes twice for one instance, or the sum
(profile copies + world copies) for an item changes without a logged
despawn/grant.
Pending: `issue-f671d8d149fd`.

#### R-LUAU-WEAPON-01 — grant/equip through the weapon runtime owner

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Luau-granted player weapons | `ServerPlayer` weapon fields; attack owner | - | 2026-12-10 |

`player.grant_weapon` inserts the weapon into `ownedWeaponIds` and
initializes its `ServerWeaponRuntime` exactly like spawn init (magazine,
reserve via `initialReserveAmmoForDefinition`, cooldown cleared); it is
idempotent and does not reset a live runtime's ammo. `equip_weapon` sets
`equippedWeaponId`/`equippedSlot` only when the registry definition exists,
the runtime is initialized, and `serverCommunityWeaponAllowed` passes —
the same checks as native equip resolution. Firing/swinging then goes
through the normal attack input and `server-attack.cpp`; there is no
`weapon.swing` damage capability and no second damage path. Grants survive
respawn because spawn rebuilds runtimes from `ownedWeaponIds`. Rejoin
survival is **not** claimed: `ownedWeaponIds` is per-session, so a rejoining
script must re-grant from the persisted profile items (recorded gap).

Good events: `luau.player.weapon_grant`, `luau.player.weapon_equip`, then
native `weapon.action.start` and `server.damage.applied` for a real attack.
Bad events: grant/equip of an unknown or weapon-set-disallowed id
(`luau.player.weapon_rejected`); an equipped id with no initialized
runtime reaching the attack owner.
Falsifier: a granted weapon fires with different damage/cadence than the
same native-held weapon, or equip succeeds while the attack owner rejects
it as not equipped.
Pending: `issue-f671d8d149fd`.

Viewmodel note (observed run `20261211_005317`, gen 1195): a server-side
`equip_weapon` does not push the local player's WeaponSystem equip until
respawn (`weapon.spawn.equipped_applied`); a client `agent.shoot` before
respawn therefore fires with `weapon=""` and sends no attack packet. The
attack owner accepts the granted weapon once the client equips it (native
`equipweapon` intent resolves against `ownedWeaponIds`) or after respawn.
Closing the immediate-viewmodel gap is presentation replication work for
the weapon owner, not a second equip path.

#### R-LUAU-GRAB-01 — generic grab for parts and actors

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | gravity-gun style holds | parts: `ConstraintSystem`; actors: Luau host `HeldActor` in the fixed-tick script phase | - | 2026-12-10 |

Parts keep the existing spring constraint. Actors (NPC or player) are held
by the server script phase: each tick the held actor is pulled toward the
holder's eye + forward × distance anchor with a speed-capped spring, and
its authoritative position/velocity (and the NPC body's) are written before
replication. The held actor's own movement input cannot escape the pin
while held; the holder cannot be the target; a dead, disconnected,
respawned (generation changed), or missing target/holder releases the hold
with `luau.actor.hold_lost`. Release applies the current velocity; throw
sets forward × speed + a small upward component. Release damage for parts
uses the native body-contact owner unchanged. **Thrown-actor landing
damage has no native owner today and is not invented here** — that gap is
recorded in the issue, not papered over with a second formula.

Numbers: distance is clamped only to the literal metric range
0.01..999999 m; `strength` is the authored pull-speed cap (m/s), `0` =
owner default. Authored values are otherwise not silenced-clamped.

Good events: `luau.actor.grabbed`, `luau.actor.hold` (1 Hz),
`luau.actor.released` / `.thrown`; for parts `impact.body_contact.applied`.
Bad events: hold survives holder disconnect/death; a client-driven actor
(the target's own input) moves the held actor off-anchor at snapshot;
`luau.authority.attempt`.
Falsifier: a held actor's replicated position is not pulled toward the
anchor, or a part throw produces no native contact damage.
Pending: `issue-f671d8d149fd`.

#### R-LUAU-PROMPT-01 — script interaction prompts replicate to remote clients

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Luau `interaction.add` targets | networking snapshot owner + client `InteractionSystem` | - | 2026-12-10 |

The server sends one revisioned, chunked, reliable snapshot of its
script-owned interaction targets (id, position, radius, label, tag,
enabled) on join and whenever the set changes. The client registers
presentation-only targets under owner `luau-remote`; activating one only
presents — the shared F interact input bit still reaches the server, which
remains the activation authority (`luau.interaction.activate`). A reload
that removes a target unregisters its prompt. Unresolved anchors never
register at the world origin (positions are explicit server values).

Good events: server `luau.snapshot.sent` (kind=interactions); client
`interaction.prompt.shown` with owner `luau-remote` near the target;
server `luau.interaction.activate` on F.
Bad events: prompt at the origin for a missing target; a removed target
still prompts after reload; client activation changing server state
without the server event.
Falsifier: a remote client in range sees no prompt, or sees a prompt the
server no longer lists at the current revision.
Pending: `issue-f671d8d149fd`.

#### R-LUAU-REMOTE-01 — project-hosted world and client script distribution

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | joined-client presentation scripts | networking snapshot owner; `LuauScriptHost::applyRemoteClientProject` | - | 2026-12-10 |

A dedicated server launched with `--luau-project <id>` pins its project at
startup and advertises it in the chunked snapshot. The snapshot carries
**client-context documents only** (sorted unique capabilities,
`context=client`, per-doc SHA-256 and byte length, manifest content hash,
revision). The client validates size, hashes, UTF-8, capability shape, and
world/project lineage, then applies them through the normal host reload;
a client that already owns the same local project keeps its local copy
(host exclusion, mirroring the map-config sender). Live script edits
rebroadcast a new revision; unchanged scripts keep their VMs. Server-context
documents are never sent, and a client script still cannot call server
capabilities (`luau.api.denied`).

Numbers: chunking mirrors the map-config owner — 1024-byte reliable
chunks because the datagram budget is 1200 B. The MVP payload cap is
256 KiB with a loud rejection event above it (the 4 MiB store cap remains
the project limit; raising the wire cap needs a pacing design, recorded
as a gap). Approval UX for downloaded projects is a later distribution
decision; this MVP is bounded to client-context, capability-gated,
hash-validated presentation scripts from the joined server.

Good events: `luau.remote_project.received` + `luau.script.loaded` on the
remote client, then its presentation events; `luau.script.reloaded` after
a live edit.
Bad events: hash/size/context validation failure leaves the previous
client runtime active (`luau.remote_project.rejected`); a server-context
document in a snapshot is rejected whole.
Falsifier: a remote client that never opened the project runs the client
script without the snapshot, or runs a tampered/mismatched revision.
Pending: `issue-f671d8d149fd`.

Decision log (2026-12-10, `issue-f671d8d149fd`, handoff
`2026-12-10-luau-sandbox-items-tools-handoff.md`): one native owner per
slice (drops, weapon runtimes, constraint/physics or host pin, interaction
system, snapshot distribution); item identity is the drops owner's
instance id with the profile items map as inventory; drop reuses the
existing Backspace `item_drop` path; actor grab holds players and NPCs
server-side with generation-checked release; prompts and client scripts
share one chunked reliable snapshot packet with a kind discriminator;
`--luau-project` is the MVP hosted-world identity. Alternatives rejected:
a second Luau inventory (would fork conservation), a `weapon.swing`
capability (second damage path), per-target prompt packets (churn/budget),
and sending server scripts to clients (authority leak). Open decisions
carried forward: interaction snapshot pacing at scale, wire cap above
256 KiB, downloaded-project approval UX, thrown-actor landing damage
owner, and weapon re-grant on rejoin.

## Review checklist

- [ ] Read rpg.md §Scripting, rpg-vertical-plan.md slice 7, world-projects,
      world-overrides, profile sync, networking event contract.
- [ ] Confirm no API can reach network/files/OS/secrets.
- [ ] Confirm the server script phase cannot interleave with gameplay iteration.
- [ ] Record measured operating envelopes and host-safety evidence in the implementation issue.
- [ ] Confirm approval UX and hashing.
- [ ] User-selected Luau direction and dependency approval are recorded
      separately; no arbitrary C++ reflection or unsafe API access is possible.

## Complete RPG authoring outcome

Project Lua composes NPC decisions and attacks, weapon/effect combinations,
spawn rules, teleport requests, environment settings (fog, rain, ambient color,
day/night), nearby sounds, block creation/removal, damage, knockback, and item
grants on touch or interaction. Runtime parts support box, sphere, cylinder,
cone, wedge (triangle), and profile shapes with raw density, friction,
restitution, damping, and gravity; deformation is opt-in and reuses the
destructible owner. Every call resolves a reviewed, versioned generic capability
in its existing C++ owner. A missing capability is added once to that owner; new
content combinations then need no per-content C++ code.

Saving a script activates the next valid project revision as close to zero
latency as the system can safely achieve. Script edits do not trigger native
C++ compilation. The visible output pane identifies the source file, line, and
error; rejected edits preserve the last valid revision. Reload is event-driven,
not dependent on a periodic one-second poll. Server scripts may request
server-owned operations, while client scripts request presentation only.
Scripts cannot access arbitrary files, network, operating-system resources,
processes, or secrets, and cannot bypass combat, physics, collision, or profile
owners.

The implementation issue owns phase order, current source paths, build and
runtime status, unresolved API/security decisions, and measured reload latency.
Every capability above remains part of this target independent of issue order.
## Open decisions

- Whether one source document declares both server and client sections, or a
  project pairs server/client documents that share a revision and API registry.
- The stable exact-object ID format. It must survive edits; content hashes are
  revision integrity checks. Group targeting may additionally use stable tags
  or kind IDs.
- The account and distributed-storage design: key custody and recovery,
  encryption, synchronization, and how ownership and authorization are proven.
  Keep Luau isolated from keys and credentials; route persistence scopes and
  currency semantics to the data-saving and real-world-value currency owners.
- The project folder's canonical AppData path and external file-change
  notification mechanism. Lua source remains portable UTF-8 text, and script
  execution must not receive general filesystem access.
- The measured one-second edit-to-visible-change metric. Define start at the
  external save notification and end at `code_editor.live_reload.applied` plus
  the first behavior-specific runtime event for that revision; report both
  intervals so validation and visible effect latency are distinguishable.
- The generator input and ownership for each project's readable behavior spec:
  which requirements are creator-authored, which are inferred from assets or
  scripts, and how generated good/bad events are reviewed before they become
  acceptance criteria.

## Decision log

### 2026-12-20 — Generic authored NPC movement input

Decision: add `npc.set_move_input(actor_id, input)` and
`npc.clear_move_input(actor_id)` as bounded server-only capabilities. An
accepted call allocates one `decision_id` per actor and emits
`luau.world.npc_move_input` with the active `source_hash` and input fields
(`x`,`y`,`jump`,`dash`,`down_dash`,`sprint`,`crouch`,`ticks`). While active the
native movement boundary uses the script input directly through the shared
movement kernel and skips `NpcBrain::decide`/behavior-preset translation;
native emits `npc.move-input.applied` on the first applied tick and one
`npc.move-input.outcome` per decision with actual path/net displacement.
Malformed or unknown-actor calls emit `luau.world.npc_move_input.rejected` with
`reason_code`. Rejected alternatives: extending `npc.request_goal` (still
native navigator/preset policy), adding public `Npc` fields (recompiles ~100
dependents), and reusing the behavior-module ABI (keeps preset dependency).
Falsifier: live script edit changes the direction of actual NPC displacement
under the same living actor without rebuild/respawn; invalid edit keeps the
old revision moving; mutation fails and restore passes. Rule: R-NPC-MOVE-01.

### 2026-12-19 — Authored NPC goal requests carry decision identity and outcomes

Decision: `npc.request_goal` keeps its name and owner
(`api_npc_request_goal` -> `NpcSystem::requestGoal` -> `NpcNavigator`) but now
allocates one `decision_id` per accepted actor request and emits one
`luau.world.npc_goal` row per accepted actor with the active script
`source_hash`; malformed fields (unknown `kind`, non-finite position, negative
tolerance/distance, duration outside `(0, 600]`) and unknown actor ids emit
`luau.world.npc_goal.rejected` with `reason_code` and apply nothing. Native
reports the outcome once per decision through `npc.goal.outcome`
(`reached`/`expired`/`superseded`/`cleared`/`preempted`) and carries
`goal_decision`/`goal_script_hash`/`goal_source`/`goal_pos` on
`npc.goal-changed`. Rejected alternatives: a second NPC-decision event name
(one event one thing and the capability manifest already names
`luau.world.npc_goal`); implicit clamping of duration/position (hides authored
mistakes and contradicts the no-silent-clamp rule); ignoring unknown ids as
before (indistinguishable from success). Falsifier: stale hash after a
rejected edit, missing outcome, or per-tick goal events. Context:
`issue-b3d7a9a0efb8`, `ctx-892917164b79`. Rule: R-NPC-GOAL-01.

### 2026-12-21 — Map-bound world project supplies a script-owned NPC policy

Decision: a server with no explicit `--luau-project`/`MIMITA_LUAU_PROJECT`
override uses the WorldProjectStore project whose ID equals the loaded map ID
when it exists. Its `working/scripts/*.luau` are the editable server policy.
An accepted `npc.request_goal` owns that actor's navigation/role policy while
its bounded lifetime is active; native mode policy must emit
`npc.policy-owned`/`npc.policy-released` and must not choose a competing
Payload role, Return latch, travel slot or home-press for the owned actor.
Optional script-authored goal `label` text joins accepted requests to
`npc.goal-changed` and `npc.goal.outcome` without a mode-specific event.
Rejected alternatives: hardcoding `scripts/modes/payload` in C++ (not
editable in a world project and not reusable across maps), leaving native
Payload role/Return/home policy active beside a script goal (silent competing
owners), or adding a payload-only decision event (not reusable). Falsifier:
Payload on `mimita-pipes` must load the map project without a launch override,
produce role-labeled goals for the same living actor across a live edit, keep
the prior revision on invalid syntax, and show zero native role/Return rows
after `npc.policy-owned`. Context: `issue-676d43d88c5a`, `issue-b3d7a9a0efb8`.

### 2026-12-15 — Luau owns NPC route policy; native navigation returns facts

Decision: an NPC Luau policy selects the destination, route candidate,
traversal/technique, commitment and replan timing. Native C++ may run bounded
navmesh/graph algorithms and return reachable route candidates, costs and
transition facts, then execute the selected movement through shared physics.
The native navigator must not silently own NPC route scoring or tactical
replanning. Motion recordings are tick-accurate demonstrations and regression
references; live policy adapts reusable skills to current state and goal rather
than replaying absolute positions. Context: `issue-b3d7a9a0efb8`.

### 2026-12-13 — Luau authors NPC behavior over the native C++ base

Decision: NPC decision-making and character-specific behavior are authored in
server Luau. A script calls the reviewed native C++ capability base to read
bounded actor/world facts and request legal actions. C++ remains the shared
mechanism for fixed-tick execution, navigation queries, movement and physics,
collision, weapon/ammunition/cooldown rules, authoritative contact and damage,
networking, and rendering/animation evaluation. It validates and applies the
requested action; it does not choose the NPC's behavior policy.

This applies across modes, not only a Lua-authored mode. A role or actor preset
selects the script and its permitted capabilities. Behavior edits that fit the
existing APIs activate through Luau without editing or rebuilding C++. If a
scenario needs a new engine ability, add one reviewed generic C++ capability
with an owner, arguments/results, authority and proof event, then call it from
Luau. Do not add a one-off C++ NPC policy or weapon-specific API. Existing
behavior profiles may supply tuning data to a script, but they are not a second
decision-policy owner; Luau selects and sequences actions.

The earlier 2026-12-10 decision that Luau owns NPC policy is confirmed and made
explicit as the default NPC architecture. The user request is recorded in
`issue-b3d7a9a0efb8`. This is desired behavior, not a claim that every existing
NPC policy has migrated or that every required action capability is already
available.

### 2026-12-13 — One generic attack request carries authored move selection

Decision: player input and Luau NPC policy use the same generic weapon attack
request and server execution path. The request identifies the equipped weapon
instance and authored action/move; the server validates it and dispatches the
declared reusable execution component. SwordSword modes and SSBM move IDs are
request data, not separate packet types or weapon-specific server paths.
Continuous physical Mode 1 contact may produce repeated contact evidence
through the shared melee contact-batch path; that evidence is not a new
weapon-specific attack-request protocol and never awards damage outside the
shared authoritative contact/damage owner. Evidence and migration are tracked
by `issue-b3d7a9a0efb8`.

### 2026-12-10 — Luau is the mode-behavior language; the VM is swappable

Decision: over time Luau becomes the language C++ calls for *behavior* in every
mode, including RPG and Rocket League. Native code keeps mechanisms
(process/loader, device/input, transport, memory/threading, physics/collision
solvers, persistence, logging) and authoritative state. Luau owns decisions,
rules, state machines, NPC policy, weapon/effect composition, UI flow, and
presentation. A behavior counts as migrated only when its decision/policy is
Luau and the C++ side is an atomic mechanism; a thin wrapper that still needs a
C++ edit to fix the behavior does not count (see
[hot-layer latency and language](../hotreload/hot-layer-latency-and-language.md)).

The capability registry is the stable contract. Names, arguments, results,
context, authority, failure, owner, and proof event remain stable if Luau is
later replaced by LuaJIT or another hot-layer runtime; only the host/binding
layer changes. LuaJIT is a performance option, not a drop-in replacement, and
is not approved today.

Migration standard: for each mode, pin a native reference run and a Luau run
with the same map, inputs, seed, build/generation, and conditions; compare the
required `events.jsonl` names/fields/numbers; require no
`luau.authority.attempt`, `luau.client.state_write`, unexplained
`luau.tick.budget_exceeded`, or disagreement outside a defined failure path;
record both journals and the first divergence; delete the native policy path
only after the Luau path passes. The RPG capability map is
[luau-rpg-capability-gap.md](luau-rpg-capability-gap.md).

Metric units: new and migrated capabilities express positions, distances, and
sizes in real-world metres. The authoring range is 0.01 m to 999,999 m; the
engine does not silently clamp an authored value inside that range, and invalid
or non-finite values are contained at the affected entity with one event.

Reward/economy audit: a server-confirmed reward must carry its chain (kill,
damage contributions, share, reward, profile revision). An audit failure holds
or denies the reward and broadcasts a server-owned
`DISAGREEMENT_SUSPICIOUS_REWARD` alert (red, black smoke, loud cue, ~1 s,
visible to every client, rate-limited). The alert is visibility, not a ban and
not cryptographic proof; the server remains the authority.

### 2026-12-10 — Luau is a general engine-composition language

Decision: Luau is intended to compose any reviewed engine capability into
many kinds of experiences, including modes such as chess that do not exist yet.
The target is a small set of strong, atomic engine operations that creators can
combine, rather than a separate C++ implementation for each authored game.
Scripts in an enabled world start automatically and keep running until stopped,
paused, disabled, failed, or unloaded. Runtime proof uses the existing
`events.jsonl` system and the bounded good/bad event contract in this spec.

The project starts as a simple editable world with a large flat floor, spawn
point, starter actor, object hierarchy, script folder, useful templates, and
reusable sample assets. One script can target many matching objects (for
example, all hostile NPCs), while exact references select one object and
selectors match groups by stable tags or IDs. References resolve by project
identity rather than relative folder depth. Object identity must remain stable
when object data changes; content hashes verify a revision's bytes and are not
by themselves a suitable mutable-object identity. The concrete ID format
remains open for owner review.

Project files should begin as human-readable files under the user's AppData
project directory and remain editable in-game or in an external editor. Saving
a Lua file updates the active project and applies valid behavior in the running
world without compiling C++. Asset edits use the same project history model,
with hash comparison, recoverable backups, and revision diffs. Luau may compose
NPC behavior, part spawning, animation, physics settings, and available
movement modes through their owning engine APIs; missing generic operations are
added once to their existing owners. Creator-authored behavior may later be
reviewed and frozen into C++, but that is a separate source-conversion step.

For networking, shared source may define server-authoritative behavior and
client-local presentation, but each execution context receives only its
declared capabilities. Server scripts request shared changes through the same
validated engine owners used by gameplay; accepted server state is replicated
to clients by the existing network path. Client scripts can request local
presentation such as fog and cannot directly write shared state. A server may
request a client presentation action through an explicit validated message or
replicated event; it does not execute code inside a client's VM. Whether one
source file contains both context sections or the project uses paired files
remains open. A capability is not exposed by arbitrary C++ symbol lookup: each
reviewed registry entry declares its API name/version, context, capability,
argument and result schema, owner, failure behavior, and proof event, and is
used to generate the binding, docs, and completion.

World projects and assets are intended to support three explicit persistence
scopes: one game, a creator-defined group of games, or platform-wide. The user
also wants a durable platform identity and distributed access to projects,
assets, and account data, with strong protection for sensitive data. This is a
product direction, not an approved cryptographic or storage design: key
custody, recovery, encryption, synchronization, moderation, and server
authority require review under the account, data-saving, distribution, and
real-world-value currency specifications. Luau must not receive private keys,
credentials, or general account authority. The editor's first error surface is
the terminal; an in-game editor output pane and optional clickable tips should
reuse the same diagnostics, source revision, and line information. Feedback
submission is opt-in and must not send project contents or sensitive data
without explicit review and user action.

Every project should have a generated, human-readable behavior specification
and event acceptance checklist. For example, a physics-toy project can state
that interaction spawns a crate, pickup attaches it to the tool, throwing gives
it velocity, and impacts damage the crate and targets; bounded runtime events
prove each step. Valid script edits should become visible within one second;
this is a measured target, not a current result. Agents should be able to read
the project spec, source, event journal, and current revision to diagnose and
iterate without guessing.

Rationale: the user wants Lua to unlock new compositions such as chess and
physics toys from reusable engine primitives, with shared scripts for groups,
live external editing, portable readable projects, and event-based proof. This
keeps native code as the owner of authoritative systems while making creator
content broadly programmable.

Evidence/context: user response recorded under the stable source reference
`workmode:2026-12-10:luau-authoring-answers` (`ctx-92ce7638086f`); related trackers are
`issue-5534074d9309` (Creator Studio/Luau) and `issue-f671d8d149fd` (RPG and
live authoring). No implementation or runtime proof is claimed by this decision.

### 2026-12-08 — Creator contract: many-to-many bindings, coroutine waits, raw physics, separate programs

Decision: scripts bind many-to-many to kinds and instances, live in their own
project folder, and declare targets, events, cadence, and capabilities; a kind
may run N scripts and a script may target N kinds. Scripts may run every fixed
tick, every N ticks, or on events, and `while true do wait(seconds) end` is a
coroutine that yields N ticks; ticks are the internal unit and seconds are shown
to the creator. Authored numeric and physical values are unrestricted and
unclamped; invalid results are contained at the affected entity (disabled, one
loud event, baseline restore) while the session continues. The host schedules
and balances script work so creators do not feel a fixed user-facing limit.
Runtime parts support box, sphere, cylinder, cone, wedge (triangle), and profile
with raw density, friction, restitution, damping, and gravity; deformation is
off by default and opt-in. The public library is the world-project dependency
surface (scripts, models, sounds, and other assets) with provenance. An in-game
feedback/issue action routes to the repo and the configured Discord/site
channel. Sub-second C++ source editing is a separate later hot-module program,
not part of Luau v1. Collaboration conflict policy, voting, and decentralized
sync are a separate specification/issue.

Rationale: the user wants one shared script per kind rather than per-instance
copies, creator-chosen scheduling with ticks as the truth, unrestricted
authoring to find real limits, strong physics composition, and a feedback loop
that turns missing capabilities into issues. Keeping C++ hot-editing and
collaboration as separate programs keeps the first Luau delivery shippable.

Evidence/context: user contexts `ctx-24f4ce201a71` and `ctx-c74d3f8766f7`;
issue `issue-5534074d9309`.

### 2026-12-08 — Luau authors complete games through a visible shared engine

Decision: treat Luau as a composition language for complete games and mode
rewrites, backed by an inspectable and forkable C++ engine. Scripts use common
events and actions across actors and objects, normalized input actions,
event-driven activation, and safe-boundary live reload. Server scripts request
authoritative behavior through shared owners; client scripts remain sandboxed.
The editor, terminal, external tools, and AI agents share project files,
revisions, diagnostics, and API documentation.

Rationale: the user wants creators to combine and extend MiMITA capabilities
without being limited to existing modes or editor buttons, while keeping the
engine understandable and usable by both Lua and C++ developers.

Evidence/context: user context `ctx-24f4ce201a71`; issue
`issue-5534074d9309`. The C++ extension mechanism, runtime safety boundary,
and collaboration conflict authority remain open in the companion code editor
spec.

### 2026-12-07 — Luau composes RPG content over existing owners

Decision: make the capability registry a cross-cutting RPG authoring layer,
not a feature deferred until all RPG slices are finished. Use it to compose
actor parts, project assets, animation/sound references, weapons, effects,
spawn rules, and bounded behavior. Keep high-cost simulation and authority in
existing C++ owners; add missing generic operations once, then reuse them from
content. Keep numeric tuning and asset references in project data where those
owners already use JSON.

Rationale: the same core capabilities should produce reusable built-in and
community content without one C++ implementation per monster, while server
authority and performance budgets remain testable.

Evidence/context: `ctx-6f811417a3b6`, `issue-f671d8d149fd`, and the existing
`docs/specs/creators/monster-authoring.md` content workflow. This decision is
specification, not implementation or runtime proof.

- 2026-11-29 — Luau was documented as a candidate and gated pending explicit
  product direction. Rationale: arbitrary code execution is a security
  boundary; the game must boot and play without scripts.
  Context `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
- 2026-12-04 — The user selected Luau for the Creator Studio code/place editor
  and asked for editable worlds and editor automation. This removes the product
  direction gate, while interpreter dependency review, owner agreement, and the
  sandbox implementation gate remain. See
  [Creator Studio code editor](../creator-tools/code-editor.md).
  Context `ctx-5762bdd1075c`, issue `issue-5534074d9309`.
- 2026-12-04 — Pin upstream Luau `0.748` as the first implementation target.
  The official upstream release uses MIT terms and provides a C API with
  sandbox helpers; MiMITA still owns capability isolation, per-script limits,
  and interruption. Disable authored-script native codegen until measured and
  security-reviewed. Sources: [release 0.748](https://github.com/luau-lang/luau/releases/tag/0.748),
  [sandbox guide](https://luau.org/sandbox/),
  [C API](https://luau.org/api/), and
  [upstream README](https://github.com/luau-lang/luau).
  Context `ctx-5762bdd1075c`, issue `issue-5534074d9309`.
- 2026-12-07 — Keep performance-critical mechanisms in C++ and expose
  reviewed, versioned operations to Luau for NPC policy, weapon composition,
  and authored effects. Use event-triggered source reload and safe-boundary
  activation; JSON remains the owner for ordinary numeric tuning. New native
  operations need a C++ build; edits using registered operations need bytecode
  compilation only. Context `ctx-f83b660f8d0a`, issue
  `issue-5534074d9309`. This records the composition model; measured operating limits remain issue-owned.
- 2026-12-08 — RPG scripts must compose the user-selected NPC, combat, item,
  environment, audio, and world-edit operations through reviewed generic APIs.
  Saving a valid file activates it as close to zero latency as safe; failures
  identify file/line and retain the last valid revision. Missing native
  operations are added once to their existing C++ owners. This supersedes the
  narrower staged RPG API list; security and numeric-budget choices remain
  tracked in the RPG issue. Context `ctx-1e88c5f7b76c`,
  `issue-f671d8d149fd`.
- 2026-12-10 — A reload swaps scripts independently: scripts keyed by stable
  `script_id` whose source hash, path, and manifest are unchanged keep their
  VM, coroutine, callbacks, and memory; only added or changed scripts compile
  and restart; removed scripts stop at the safe boundary. A rejected candidate
  leaves every active script untouched. Rationale: a whole-project restart
  destroyed long-running world state for an unrelated edit and made behavior
  latency depend on project size. Good events: `luau.script.reloaded` for a
  changed script (with `from_hash`/`to_hash`), `code_editor.live_reload.applied`
  once per swap, and unchanged scripts emit no `luau.script.stopped` /
  `luau.script.started`. Bad events: `code_editor.live_reload.rejected` with
  the active hash preserved. Context `ctx-8269cdc29081`,
  `issue-5534074d9309`; runtime proof clipped to generation 1172 followed in
  the issue thread.
### 2026-12-10 — grab/raycast/input capabilities, persisted script logs, live loop

Decision: expose the physics-playground primitives through the one capability
registry and keep the live loop as the primary authoring path:

- `world.raycast(player, max_distance_m)` returns the nearest world/part/actor
  hit with stable kind/id, point, normal, and metric distance;
- `part.grab` uses a spring constraint with optional `distance`, `strength`,
  `damping`, and `max_force`; `part.set_grab_distance` and `part.release` are the
  wheel/release surface; the body stays dynamic and collides;
- `player.input(player_id)` exposes held attack/grab/interact, attack-pressed,
  and one tick of wheel delta; the wheel command is `luau_scroll`;
- `log.warn` and `log.error` persist to the same `events.jsonl` at Important;
  `log.info` remains Verbose;
- the creator edits `.luau` files, reads the same run journal, and edits again;
  no rebuild for script-only changes. A new native capability still needs one
  build, after which it is live.

Why: the creator asked for the gravity-gun/playground loop and for
`events.jsonl` to be the one error log, with no separate Lua logging path.

Context: `ctx-b2ec594c8a99`, `ctx-e1a26f9a2525`, `issue-5534074d9309`.
Runtime proof is pinned to the generation that first compiles these bindings and
is recorded in the issue thread, not in this decision entry.


### 2026-12-10 — RPG slices 2-4 capability delivery (content stays with the creator)

Decision: deliver slices 2-4 as reviewed capabilities only; the human creator
authors the healing pool, zones, shop placement, and monster rules as world
content afterwards. Native code keeps every mechanism and authority.

- `reward.on_kill(record)` and `combat.on_hit(record)` are bounded
  per-tick feeds drained from the existing reward and damage owners. They
  are read-only projections: no second reward ledger, no second damage path,
  and a script cannot change the awarded value.
- `reward.get_share(kill_id, player_id)` reads the one per-victim damage ledger
  used by `R-REWARD-SHARE-01`; it never mutates it.
- `shop.purchase(player, offer)` constructs one shop request and calls the
  existing server shop transaction owner, so the accepted revision, result
  packet, broadcast, idempotency, and `rpg.shop.purchase.*` events stay single.
- `effect.spawn`, `ui.damage_number`, and `camera.shake` are client
  presentation only and use the existing effect, damage-number, and camera
  owners.
- `actor.spawn/remove/heal`, `npc.set_behavior/set_loadout`,
  `interaction.add/on_activate`, `trigger.on_touch/on_leave`,
  `environment.set`, and `world.set_spawn/return_to_spawn` dispatch to the
  existing NPC, interaction, environment, and respawn owners; a missing narrow
  owner operation is added once to that owner.
- Proof events: `luau.reward.kill`, `luau.combat.hit`, `luau.shop.purchase`,
  `luau.effect.spawn`, `luau.trigger.fired`, plus the unchanged native owner
  events (`kill.reward`, `server.damage.applied`, `rpg.shop.purchase.applied`).
  Bad events: `luau.api.denied`, `luau.authority.attempt`, and any duplicate
  reward/damage application.

Why: the creator asked for capabilities they can compose, not a second content
pipeline. Keeping the feeds as projections preserves one owner per visible
quantity and lets the native path remain the reference until the Luau path is
proven 1:1.

Context: `issue-f671d8d149fd`; the capability map is
[luau-rpg-capability-gap.md](luau-rpg-capability-gap.md).

### 2026-12-29 — Interactive Lua proof capture

Decision, context `ctx-c515ade87ef8`, issue `issue-551d13c0da34`. Creators need to trace a
visible button through native input, Lua API use and handler outcomes in the
process journal. Keep ordinary API aggregates for continuous play and allow
explicit script-filtered per-call capture for debugging. Log authorization
separately from operation results. GUI button state changes report on-screen,
hover, press and click state. A rendered widget alone cannot prove its action
succeeded. Verify a click against its native event, script outcome and the
feature owner's applied event. Missing evidence leaves the action unproven.

Set `MIMITA_LUAU_TRACE_SCRIPT` in the process environment before launch to a
script ID, or `*` for all scripts. The host emits `luau.api.checked` for each
capability check and `luau.handler.completed` for callback returns. These
events can be very frequent for tick handlers. Limit capture duration and
unset the variable for normal play. `gui.button.state` reports state changes
in the native GUI host. Its `on_screen` field checks rectangle intersection
with the design viewport and does not establish lack of occlusion.

### 2026-12-15 — Discoverable capability registry v2 (C02)

Decision: promote `config/luau/capabilities.json` from static metadata to the
runtime-validated schema-v2 declaration behind one unified registry for Lua
bindings, console commands and native adapters; expose console `functions
list/describe/call/validate/remote/remote_call` and Lua
`mimita.functions.list/describe/call`; enforce permission/context/remote-safe
policy and emit `creative.capability.{described,called,denied}` plus the
aggregated `luau.api.call` proof event. Rationale: issue-0e45626f7eda requires
humans/AI agents to discover, understand and execute authorized capabilities
without inspecting the repository, with drift proof and no raw native/OS/file
exposure. Alternatives rejected: static docs-only metadata (drifts and cannot
enforce permissions), separate console/Lua registries (two owners and duplicate
metadata), exposing console commands remotely by default (private state), and
emitting only per-call `luau.api.call` without aggregation (log volume at 60 Hz).
Remote-safe entries are restricted to read-only, non-persistent entries and must
be explicitly listed; forbidden native/OS/filesystem namespaces are rejected by
both runtime and `devscripts/luau-api-docs.py --check`. Falsifiable check:
`python devscripts/quality/test_capability_registry.py` passes current registry
and intentional duplicate/missing-field/missing-event/renamed-binding/stale-doc/
remote-leak mutations; runtime scenario `devscripts/scenarios/capability_registry_v1.json`
passes with described/called/denied/luau.api.call/denied events and no
`luau.world.part_spawned` side effect. Context: `issue-0e45626f7eda`,
`ctx-2375c6142752`.

### 2026-12-16 — C03 Lua-native application layer (editor context, default-deny, GUI bindings, hot reload state/jobs)

Decision: extend the existing Luau host with an explicit `editor` script context
(kind `editor_automation`, `@context editor`, optional `@state_schema N`) ticked
with presentation runtimes and rendered through a bounded immediate-mode widget
host (`src/luau/luau-app-ui.{h,cpp}`) that dispatches every draw/input/scroll/
focus operation to the existing ui-system/gui-coord/ui-text-input owners. Add
reviewed `mimita.gui.*`, `app.*`, `state.*`, `input.*`, `window.*`, `clipboard.*`,
`notification.show`, `project.file_*`, `file_dialog.*`, `job.*`, `video.*`,
`render.postfx`, and `creative.*` (same C01 operation envelope) bindings with
schema-v2 registry entries. Empty capability manifests are default-deny in all
contexts (`world`/server, `editor`, `client`, `luau_eval`, scratchpad/editor
Run); unsafe libraries (`io/os/package/debug/require/dofile/loadfile/load/
loadstring/getfenv/setfenv`) are stripped in both the host and `LuauRuntime`,
and `LuauRuntime` gates C01 `creative.*` functions through its manifest (empty
list denies; console `luau_eval` is an explicit reviewed `creative.*` grant so
existing C01 scenarios remain valid). Hot reload compiles candidates per script;
an invalid candidate emits `luau.script.failed` + `code_editor.live_reload.rejected`
with file/line/active hash while peers and the previous valid VM for that id stay
active. Script state lives in a host-owned `mimita.state` table; same-schema
reloads preserve it (`luau.script.state.preserved`), schema changes call
`migrateState(oldSchema, oldState)` or discard explicitly
(`luau.script.state.migrated`/`discarded`). Background jobs capture the VM
generation; completion/callbacks are delivered only at a host tick on the same
live generation, and reload/unload cancels pending jobs
(`luau.job.cancelled` `script_reloaded`/`generation_unloaded`). File access and
file dialogs are confined to the active project working directory; remote-safe
remains false for all new mutating/GUI bindings. Rationale: issue-85403918c14e
requires Lua-authored windows/layouts/buttons/input/hover/drag-drop/focus/
clip/scroll/resize/shared widgets/app navigation/state/capability-registry/
operation-API integration and a minimal Lua-only reload demo without rebuilding
C++. Alternatives rejected: a new Lua-only GUI toolkit (duplicates ui-system),
keeping empty-manifest allow-all (sandbox escape), whole-batch reload rejection
(hides valid peers and drops last-good), cross-thread Lua callbacks (UAF/VM
generation risk), and unrestricted OS paths/dialogs (violates project scope).
Falsifiable check: `devscripts/scenarios/lua_app_layer_v1.json` exercises the
demo project across editor/client/server contexts and asserts operation applied
from a button click, focus/typing/drop/scroll/resize target events, positive and
denied window/input/file/dialog/job/notification/audio/video/PostFX/creative
events, per-script reject with peer applied, state preserved + migrated,
job cancelled with no post-unload completion, and reload latency <=1500 ms;
offline `devscripts/quality/test_lua_app_layer.py` validates the static
contract and 5 mutations; runtime PASS evidence is tracked on the issue. Context:
`issue-85403918c14e`, `ctx-59a8f7e88486`.

### 2026-12-23 — Persistent map GUI callbacks and cosmetic effect zones

- `mimita.object.on_click(fn)` (`object.on_click`, client/editor contexts)
  registers a bounded callback consumed by clicks on persistent map-authored
  `Button` attachments rendered by `src/luau/luau-app-ui.cpp`. The callback
  receives `{id, event="click"}` and selection emits `luau.object.click` with
  `object_id`, `event`, and `callbacks`; gameplay/profile authority is not
  exposed. Scripts without the capability are denied with no callback.
- Map `CosmeticEffect` attachments are evaluated client-side once per frame:
  entering the authored radius spawns one `EffectPart` through the existing
  effect owner and emits `creative.effect.zone.triggered` with label, centre,
  radius, distance, lifetime, cooldown, max triggers, and trigger count.
  Leaving re-arms; cooldown/max triggers bound repeated spawns.
- `child_set_value`/`child_add` decode `\n`/`\t` escapes so inline multiline
  Luau Script attachments keep their capability/context headers when authored
  from commands.

- `mimita.object.on_hover(fn)` (`object.on_hover`, client/editor contexts)
  registers a bounded callback for persistent map-authored GUI hover
  transitions; `Frame`/`Label`/`Button` widgets dispatch `{id,event}` with
  `event="hover"|"leave"` and emit `luau.object.hover`. `object.on_click`
  dispatches for `Button`, `Frame` (panel), and `Label` clicks; non-button
  clicks emit `map-editor.gui.object.clicked` and the same `luau.object.click`
  callback event. Neither callback exposes gameplay/profile authority.
- World-space persistent GUI (`mapeditor gui_world` / `gui_screen`):
  `LuauAppUi` projects the authored world anchor each render through
  `DebugVis::projectToScreen`, culls behind-camera or beyond
  `max_distance_m`, converts to design space, and emits changed-projection
  `map-editor.gui.world.rendered` samples. Clicks use the same projected rect.
- Reusable effect presets: `mimita.effect.spawn({preset="spark_burst" |
  "heal_glow" | "ring_pulse" | "confetti_pop", ...})` and map
  `CosmeticEffect` attachments with a `preset` key call the one shared
  `effects/cosmetic-effect-presets` owner, spawning a bounded composite via
  `EffectPartSystem` and emitting `creative.effect.preset.spawned`; unknown
  presets emit `creative.effect.preset.rejected` and spawn nothing.

Decision: reuse `LuauAppUi` as the one persistent map-GUI renderer and
`EffectPartSystem` as the one effect owner; do not add a second GUI/effect
engine. Context `issue-848a5ba01470`.

### 2026-12-19 — Script safety quarantine and compile diagnostics (R-LUAU-EDIT-01)

Context: creative RPG handoff item 2 (`issue-565902eed8a7`). Problem observed:
external malformed script validation used `Luau::compile`, which returns an
encoded error blob rather than throwing; diagnostics lacked the parse
line/column, and runtime budget/memory stops emitted only generic
`luau.script.failed`.

Decision: compile and external-file validation use `Luau::compileOrThrow` with
`Luau::BytecodeBuilder`, reading `ParseError`/`CompileError` location so
malformed source emits `luau.script.failed` and
`code_editor.live_reload.rejected`/`code_editor.external_file.rejected` with
`script_id`, `phase`, `reason`, `line`, `column`, `error`, and `active_hash`.
The previous valid VM for that script id stays active, and peers keep running.
Execution limits quarantine only the offending script: exceeding 250000
safepoints sets `budgetExceeded`, emits `luau.tick.budget_exceeded` with
`reason=execution_budget`, `elapsed_ms`, `safepoint_cap`, `tick`, and
`quarantined=true`; exceeding the 16 MiB VM allocation cap emits
`luau.memory.cap_exceeded` with `reason=memory_cap`, `bytes`, `cap_bytes`,
`requested_bytes`, `elapsed_ms`, `tick`, and `quarantined=true`; both also emit
`luau.script.failed` with `quarantined=true`. Other scripts and the fixed
server tick continue. Alternatives rejected: regex/source-scanning for
columns (fragile against comments/strings), whole-runtime shutdown (starves
peers), and silent allocator fallback without a quota event (masks bad
scripts). Falsifiable check: `devscripts/scenarios/rpg_script_safety_v1.json`
writes malformed guard source during playtest (expects line 4 column 17
rejection and old guard callbacks still announcing), an infinite-loop `spin`
script (expects execution-budget quarantine while `peer` keeps ticking), and a
1 MiB-allocation-loop `leak` script (expects memory-cap quarantine while the
server remains responsive), with no `luau.api.denied`, no authority attempt,
and no `process.crash`.

Decision log 2026-12-23 — issue-848a5ba01470. Server actor.spawn accepts an
optional spawn_zone ID referencing an existing monster_zone. Validate the
reference before spawning; reject unknown or wrong-type IDs. Bind the
admitted NPC to that zone for the existing server reward calculation.
The zone may be disabled for automatic spawning when a script owns activation.
This lets a creator move proximity spawning into Luau while retaining the
authoritative zone reward. Verify a single spawned NPC receives the zone
reward and an invalid reference creates no NPC.


### 2026-12-23 — Shop authoring example

Decision: Provide a Luau example for physical shop stands using R-LUAU-PROMPT-01 and the existing shop purchase owner. Authors choose offer IDs and interaction radii per stand. Prices and item validation remain in the native catalog until per-project catalogs are supported. Reject overlapping example stands to avoid multiple purchases from one interaction. The native counter UI remains a separate existing workflow. See issue-c79fe5c9a6af.


### 2026-12-26 — Luau-first game and animation authoring

Decision: The creator prefers reusable Luau libraries for procedural animation
and clip blending, with game-specific choices authored in each game's scripts.
The desired flow includes Luau-authored menus, favorites and recent presets,
sorting and random selection, a map picker, and loading GLB assets or object
sets as maps. TDM is the proposed first migration. See user context
`codex-luau-direction-20261226`.

Keep the existing avatar rig, pose application, physics and authoritative
simulation owners as reusable engine capabilities. Expose the operations
needed for a shared animation library to author state selection, look
following and blending in Luau. A project should be able to copy or import
that library and edit its behavior live. Preserve existing modes while the
replacement is verified. This is a direction for further specification and
implementation; the complete menu and TDM migration remain open.

### 2026-12-31 — Runtime authored-object access and block-bound triggers

Context: `issue-71388a825c56`, `issue-90346cebf5f2`, `ctx-36de0dc146aa`.
Problem observed: `trigger.add` accepted only standalone position/size/radius,
so moving an authored block left the trigger at its old coordinates; no Luau
operation could update an authored block's runtime color/opacity/visual while
preserving the authored base.

Decision:
- Add server-only, capability-scoped `world.get_block(id)` and
  `world.set_block(id, changes)` operating on the existing `MapConfigRegistry`
  authored blocks. Validated fields are `color`, `opacity`, `visible`,
  `enabled`, `collision`, `material`, `position`, `size`, `rotation`.
  Validation is atomic and rejects missing IDs, unknown properties,
  out-of-range/non-finite values, client context, undeclared capabilities, and a
  block already overlaid by another active script. Successful writes mutate the
  existing map owner and replicate through the existing authoritative map
  config snapshot; no second block or replication owner is created.
- Keep each script's original authored values in an in-memory overlay record
  and restore them on script stop/reload/failure/removal (`luau.block.overlay_released`);
  runtime presentation is not persisted into the map document.
- Extend `trigger.add(spec)` with optional `block`/`block_id` and block-local
  `offset`. Bound triggers derive position, half-size and orientation from the
  authored block through the map owner, refresh only when the map revision or
  block count changes, emit `luau.trigger.binding.updated` on move/resize,
  `luau.trigger.binding.missing` + deactivate on deletion/disable,
  `luau.trigger.binding.restored` on return, and `luau.trigger.binding.rejected`
  + id 0 when added for a missing block. Trigger volumes are owned per script
  and removed (`luau.trigger.removed`) on reload/removal/failure so no ghost
  trigger remains.
- Rejected alternatives: a parallel Luau-owned block table (duplicates the map
  owner and breaks editor save/load and collision parity); client-local color
  only (second client cannot observe the authoritative highlight); polling
  every block per frame (unnecessary scan; revision-gated refresh reuses the
  map owner); persisting runtime highlights into map JSON (would leak Play Test
  state into authored content).
- Falsifiable check: a Play Test scenario with a real server Luau script
  creates/uses an authored spawn-region block, updates its color/opacity on
  player touch/leave with two overlapping players (no premature reset; red
  while any player inside, restored only on last leave), moves/resizes the
  block through `world.set_block` and observes the bound trigger touch only at
  the new location (old location inactive), spawns an actor on touch, and
  observes replication on a second client; negative cases cover invalid block
  ID, invalid property, client-context mutation denial, missing/deleted bound
  block diagnostic, and script reload cleanup with no ghost trigger. Evidence
  is recorded on the two issues and in the changelog.

Replication follow-up (2026-12-31): a dedicated-server two-client run showed
that `serverSendMapConfigSnapshotToPlayer` skipped the first joiner because
`isHost` is assigned to the first accepted session for administration. In a
dedicated process that client owns no local editor/project, so skipping it
left its authored blocks stale while a later joiner received updates. Decision:
skip the map-config snapshot only for an integrated listen-server host
(`player.isHost` without a dedicated-server command line); dedicated servers
send to every connected player. The first join still gets the current snapshot
and later revisions, and client apply remains the existing authoritative
snapshot path. Falsifiable check: both clients in the two-client run log
`map.geometry.snapshot.applied` for the moved/red/black revisions and render the
same block state; the integrated listen-server host keeps sharing its local
registry without receiving a duplicate snapshot.
