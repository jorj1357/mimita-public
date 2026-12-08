# Luau world scripting (DRAFT)

Status: **DRAFT — Luau 0.748, an in-game scratchpad, and project-backed script
documents exist in source. Generation 1030 proves only the bounded P0 harness.
World gameplay bindings, event-driven external-file reload, and authoritative
world-script lifecycle are not yet runtime-proven. Continue through the owner,
sandbox, and performance gates below.**
Owner: scripting sandbox (new). Companions:
[world projects](../world-projects/world-projects.md) (packages and blobs),
[world overrides](../world-projects/world-overrides.md) (content authority),
[RPG mode](../gamemodes/rpg.md) (§Scripting intent),
[RPG vertical plan](../gamemodes/rpg-vertical-plan.md) (slice 7 gate),
[network event contract](../networking/network-event-contract.md).

## Purpose

Let a world project include small authored scripts that add content behavior —
a trigger volume that opens a gate, a monster that calls for help, a personal
skybox on the client — without executing arbitrary code on a player's machine or
letting a script bypass the game's authoritative owners.

Luau 0.748 is the selected and pinned interpreter. This spec defines the
**sandbox, capability, API, ordering, budgets, failure isolation, and evidence**
for the P0 harness and future world/editor contexts. P0 embeds the compiler and
VM but exposes no MiMITA engine API.

## Scope / does not

Does:

- define server and client script contexts and their lifecycles;
- define the exposed API surface and its capability manifest;
- define trigger volumes and fixed-tick event delivery;
- define load/validate/reload/disable behavior and failure isolation;
- define memory/instruction/time budgets and their evidence;
- define how a shared world's scripts are approved and pinned.
- define an isolated `editor` context for previewing and committing explicit,
  undoable project-edit transactions from Luau automation.

Does not:

- expose arbitrary C++ functions or enable authored gameplay scripts before
  the capability registry, authority, and per-context budgets are reviewed;
- allow network, filesystem, OS, process, environment, or secret access;
- allow a script to replace networking, collision, damage, movement, profile,
  anti-cheat, or anti-cheat-relevant authority;
- allow client scripts to grant themselves server state;
- define language teaching, a general-purpose programming environment, or a
  package manager.

## Spec as a magic wand

Desired behavior: a creator writes a small server script and a client
presentation script in a world project, wires a trigger volume, saves, and the
world plays the authored behavior for every player; a broken or hostile script
is reported and skipped, and the game still boots and the world still plays
without it. Engineering chooses the interpreter and isolation mechanism. If the
good events below are observed, no bad event escapes its defined failure path,
and the creator confirms the behavior, the spec is implemented.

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

### P0 in-process harness events

The terminal harness proves dependency and execution only. It has no world,
gameplay, or engine API capability. Its bounded edge events use the normal
event envelope plus these fields:

| Good event | When | Fields |
|---|---|---|
| `luau.runtime.compile.succeeded` | source compiled in the game generation | `source_bytes`, `memory_limit_bytes` |
| `luau.runtime.execution.succeeded` | sandboxed chunk returned successfully | `source_bytes`, `memory_bytes`, `safepoints` |

| Bad event | When | Fields |
|---|---|---|
| `luau.runtime.compile.failed` | malformed or oversized source was rejected | `source_bytes`, `reason`, `message` |
| `luau.runtime.execution.failed` | VM allocation or execution failed | `source_bytes`, `reason`, `message`, `safepoints` |

The in-game `luau_eval` command runs one source string with no registered engine
bindings, an 8 MiB VM allocator cap, a 100,000 VM safepoint limit, and a 256
KiB source cap. The safepoint count is a bounded-work guard, not a real-time
guarantee; gameplay scripts require a fixed-tick scheduler and measured
tick-time enforcement before they can be enabled.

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

- Script phase p50/p95 ms per server tick, sampled; p95 within budget.
- Memory per context and peak within cap; no growth across a 10-minute run.
- Zero `luau.authority.attempt` successes and zero client state writes in any
  test, including a deliberately hostile script corpus.
- Trigger event → script call latency ≤ 1 server tick; measured distribution.
- Reload applies at the next boundary; no script observes two versions in one
  tick.
- Game and world start successfully with every script removed or broken.

## Current state (facts)

- Luau `0.748` is pinned as submodule commit
  `3d91c9d5c280c95bfc4be63aac46012cf861d394`. Only its Common, Ast, Bytecode,
  Compiler, and VM translation units are assigned to the replaceable game
  generation; CLI, Analyzer, and CodeGen remain excluded.
- P0 build `game-dll-20261204T173050798662Z-31ca4c` published generation 1030
  (DLL SHA256 `77ee915ec611310e41de93d98fb4b8d5e484e9fe382a02593a26a9fb0ebfd15a`).
  Root-dev-loop run `20261204_174051` recorded a successful `return 1 + 2`,
  malformed-source failure, and infinite-loop interruption at 100,001 against
  the 100,000 safepoint limit. See
  `logs/2026-12-04/20261204_174051/client-01/events.jsonl` and verified proof
  `task-proof-f063b20b7621`.
- The harness creates a fresh state per `execute` call, opens Luau libraries,
  applies Luau sandboxing, and exposes no game bindings. The run did not verify
  immutable global isolation, memory-cap exhaustion, compiler binary growth,
  same-PID DLL state transfer, world API authority, or a gameplay scheduler.
  The test-run startup also failed its seated-player readiness check; its idle
  performance windows do not meet Creator Studio workload acceptance.
- `rpg.md` states the intent: sandboxed embedded interpreter (Luau candidate),
  server scripts authoritative, client scripts presentation-only, trigger
  volumes fire `onTouch`/`onLeave` on the server tick, downloaded/shared scripts
  run only after explicit signed approval, no network/secrets/outside writes.
- `rpg-vertical-plan.md` previously marked slice 7 as awaiting product approval;
  the user's 2026-12-04 choice resolves that direction gate. The dependency
  build spike is proven for the P0 harness; owner review and sandbox acceptance
  for world APIs remain open.
- World projects already forbid executing downloaded executables and keep
  packages as validated data (`world-projects.md` §3).
- The fixed 60 Hz server tick and the current network packet-size limit are hard
  constraints; scripts must not add per-frame snapshot payloads.

## Terms

- **Script**: one authored file with a manifest entry and a stable `script_id`.
- **Context**: `server` (authoritative, fixed tick), `client` (presentation),
  or `editor` (selected-project transactions only).
- **Capability manifest**: the explicit list of APIs a script may call.
- **Trigger volume**: an authored world volume that fires touch/leave/interact.
- **Op**: a queued, validated server mutation requested by a script.
- **Sandbox host**: the embedded interpreter with memory/instruction/time caps.

## Design

### Embedding and lifecycle

- Initial integration target: upstream Luau release `0.748`, built into MiMITA
  from source rather than downloaded at runtime. The immutable, signed tag
  resolves to commit
  `3d91c9d5c280c95bfc4be63aac46012cf861d394` (`git ls-remote` verified
  2026-12-04). Treat that full commit as the P0 dependency pin.
- Upstream uses the MIT license and requests user-facing product attribution.
  Carry the license and attribution with the dependency before redistribution.
- The VM supports the required C API and sandbox helpers. The embedder must
  freeze shared globals/builtins, isolate each script environment, interrupt
  over-budget scripts, and measure script memory; relying on language defaults
  alone is not sufficient.
- Initially disable native code generation for authored scripts. Establish
  correctness, authority, memory, interruption, reload, and performance proof
  before considering an additional execution backend.
- On world load: read script manifests from the pinned project version, verify
  content hashes, validate source, create one sandbox per context, load in a
  deterministic order (manifest order), and run `onWorldLoad` if defined.
- On live edit: validate the new revision, then swap at a fixed-tick boundary;
  the old sandbox is destroyed after its current call returns.
- On unload/disable: call `onWorldUnload` with a bounded timeout, then destroy.
- A script that fails validation or exceeds a cap is skipped; the world still
  loads and reports one event. Scripts are never a boot dependency.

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

The C++ game owns simulation and exposes a small, versioned capability registry
to Luau. A registry entry names one reviewed operation, its C++ owner, context
(`editor`, `server`, or `client`), API version, capability, input/output schema,
limits, and evidence event. Script code cannot resolve a C++ symbol, inspect
engine memory, or call an unregistered function. Each entry dispatches through
its existing owner; bindings do not reimplement movement, navigation,
collision, damage, weapon authority, inventory, or persistence.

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
prove balance, visual quality, multiplayer scale, or 240 FPS.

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

Required evidence: `luau.script.reloaded` or
`code_editor.live_reload.applied` identifies old/new source hash, script,
project revision, activation boundary, and measured save-to-activation
latency. Syntax, stale revision, denied API, and budget failures emit their
existing bad events and preserve the active hash. API documentation and
completion derive from this same registry.

### R-LUAU-EDIT-01 — Registered APIs and safe live script edits

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | creator scripts and live edit | `luau-scripting`; `LuauRuntime::execute`, `WorldProjectStore` | - | 2026-12-07 |

Only versioned capability-registry operations reach C++ owners. A source save
triggers validation and bytecode compilation; a valid revision activates at its
declared boundary and an invalid one leaves the prior hash active. NPC scripts
express bounded decisions through existing actor/navigation/action owners and
must not add per-frame polling.

Numbers: script limits remain those owned by the Luau runtime; save-to-active
latency p95 is at most 1,000 ms; the script phase remains inside the configured
server-tick budget.

Good events: `code_editor.external_change.detected`,
`code_editor.live_reload.applied`, `luau.script.reloaded`, and sampled
`luau.api.call` report the source hashes, capability, and activation boundary.
Bad events: `code_editor.live_reload.rejected`, `luau.api.denied`,
`luau.tick.budget_exceeded`, or `luau.authority.attempt`; each preserves the
prior active script and authoritative state.

Falsifier: a script can call an unregistered function, writes protected state,
fails to activate within the budget after a valid save, or disrupts the
configured gameplay tick budget.

### Server context

Runs inside a dedicated **script phase** on the authoritative fixed tick, after
gameplay owners have produced their state and before replication. Scripts queue
**ops**; the host validates and applies them at the same tick boundary in a
deterministic order. A script may never mutate a container the gameplay owners
are iterating.

Exposed server API (capability-scoped, all validated):

| API | Purpose | Authority |
|---|---|---|
| `world.get_time`, `world.get_weather` (later) | read state | read-only |
| `world.find_actors(filter)`, `world.get_actor(id)` | bounded queries | read-only, capped results |
| `actor.apply_damage(target, amount, source)` | damage through the shared damage owner | validated, rate-limited |
| `actor.heal`, `actor.set_speed_multiplier` (whitelist) | bounded actor changes | validated, capped |
| `entity.spawn(definition, transform)`, `entity.remove(id)` | world entities via the physical/entity owner | validated, capped |
| `actor.play_action(actor, action_id, phase)` | request an authored action/phase | server-owned action evaluator, validates ids |
| `actor.set_phase_tint(actor, phase, material_or_color)` | presentation tint of a phase | visual only, never damage |
| `trigger.on(event, fn)` | receive volume events | registration only |
| `profile.grant(player, item, qty)` | profile transaction | server-authorized op, idempotent |
| `world.give_item`, `world.set_flag` | world-scoped state | bounded, persisted with world |
| `npc.request_goal(actor, target_id)` | request that an NPC follow a stable authored target through `NavigationRequest` and the shared `NpcNavigator` | server-only, target must belong to the loaded world; path cost and repath policy stay with NPC navigation |
| `inventory.combine(player, recipe_id, ingredient_counts, event_id)` | validate a configured recipe and atomically consume ingredients/create the result through the existing RPG profile owner | server-authorized, bounded ingredient counts, idempotent event ID; requires an owner extension if no existing transaction supports it |
| `profile.grant_currency(player, amount, event_id)` | reward money for an accepted authored order through one idempotent profile transaction | server-only, bounded amount, duplicate event ID applies once |
| `actor.say(actor, text, voice_preset_id)` | submit sanitized authored dialogue to the common actor-chat owner; optional preset uses the voice-generation owner | server-only, phrase/preset validated, rate-limited, fixed-tick call queues work rather than synthesizing audio |
| `ui.notify(player, text)` | presentation hint | text-sanitized, rate-limited |
| `log.info(fmt, ...)` | bounded diagnostics | rate-limited |

Everything else (network, filesystem, OS, environment, sockets, process,
arbitrary memory, reflection into the engine) is denied and reported.

The four added capabilities are the intended minimum composition surface for
the sandwich-shop acceptance world. `npc.request_goal` binds the existing NPC
goal/navigation owner; the two profile operations must use the same
server-authoritative profile transaction and order idempotency; `actor.say`
binds the actor-chat and optional TTS owners. No capability may modify profile,
navigation, or actor-chat implementation state directly. If an owner cannot
currently perform an operation, add the narrow generic operation to that owner
and expose only its validated request shape to Luau.

### Client context

Runs on the client's presentation tick; may read replicated state and change
only local presentation: skybox/fog, local VFX, local UI, camera hints, local
audio. It may not damage, move, spawn replicated entities, write profile, or
change authority state. A client script cannot ask the server to trust a value;
requests go through the same validated server ops as a player action.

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

### Budgets and failure isolation

Proposed (tune in review):

- Server script phase p95 ≤ 2 ms per tick across all scripts; per-script soft cap
  and a hard per-call timeout (for example 5 ms) after which the script is
  stopped and `script.hung` fires.
- Memory: ≤ 64 MB per context, ≤ 128 MB for all scripts; instruction count
  capped per call; allocation churn measured.
- Calls per tick per script capped (for example 10k instructions/1k API calls);
  exceeding is `budget_exceeded`, not a tick stall.
- A script failure stops only that script; other scripts and the world continue.
- Client script frame cost included in the existing client frame budget; over
  budget disables the script for the session with one event.

## Ordering / authority / ownership

| Concern | Owner |
|---|---|
| interpreter build and sandbox caps | scripting host (this spec) |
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
- Timeout/hang: stop the call, disable the script, report; the tick is protected.
- Memory/instruction cap: disable, report, free the sandbox.
- Authority attempt: denied, reported, never applied; repeated attempts may
  disable the script.
- Unapproved shared script: never executed; world loads without it.
- Interpreter unavailable/ABI mismatch: `world.disabled`, world still plays.

## Performance budgets and evidence

- Script phase timing and p95 from the existing server tick window; per-script
  cost aggregated (1 Hz), not per call.
- Memory sampled; leak check over 10 minutes.
- Trigger volume evaluation measured against the existing contact/query cost.
- No new per-frame replication: script-driven changes travel through existing
  entity/actor replication with its existing budgets.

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

## History: attempts and related regressions

- The RPG plan deferred scripting to last and gated it.
- Before generation 1030 no Luau compiler/VM was linked into MiMITA. The P0
  harness now compiles and runs one bounded source string per invocation, but
  does not provide a code editor or project/world script behavior.

## Open decisions

1. **Sandbox acceptance**: measure binary growth and prove immutable globals,
   isolation between executions, memory-cap failure, interruption, and hostile
   source behavior against the pinned Luau dependency on supported compilers.
   Do not expose a world API until these checks and owner reviews pass.
2. **Server API final list** and numeric bounds for damage/heal/speed multipliers.
3. **Client API list** and whether client scripts may spawn local-only FX.
4. **Approval/signing mechanism** for shared scripts and who signs.
5. **Script persistence**: whether script-created world flags are profile data
   (per player) or world data (shared); propose world data with revisioning.

## Review checklist

- [ ] Read rpg.md §Scripting, rpg-vertical-plan.md slice 7, world-projects,
      world-overrides, profile sync, networking event contract.
- [ ] Confirm no API can reach network/files/OS/secrets.
- [ ] Confirm the server script phase cannot interleave with gameplay iteration.
- [ ] Confirm budgets protect the 60 Hz tick and the client frame.
- [ ] Confirm approval UX and hashing.
- [ ] User-selected Luau direction and dependency approval are recorded
      separately; no arbitrary C++ reflection or unsafe API access is possible.

## Migration phases

- **P0 — dependency review and harness (no gameplay; partially proven)**: use upstream's static
  `Luau.VM` and `Luau.Compiler` dependency closure (`Luau.Common`, `Luau.Ast`,
  `Luau.Bytecode`, `Luau.Compiler`, `Luau.VM`); omit CLI, Analyzer, and native
  CodeGen. Carry the MIT license and attribution. Route only these sources
  through MiMITA's root dev-loop build/source-manifest owner; the root
  `CMakeLists.txt` is not the production game build path. `config/source-owners.json`
  must select only the required Luau translation units as `game`; the explicit
  include roots and definitions belong in `devscripts/game_build_worker.py`,
  and the pinned submodule revision must be represented by
  `devscripts/dev_loop/source_identity.py`. Do not let upstream CLI, analysis,
  test, or sample sources enter the game DLL. The build/runtime harness is now
  proven for one bounded chunk. Measure binary growth. Still required before
  world APIs: immutable-global and
  cross-execution isolation review, memory-cap exhaustion proof, hostile
  capability tests, and game-owner review. No gameplay API is enabled.
- **P1 — read-only server API + triggers**: observe touch/leave, log, no writes.
- **P2 — server ops**: validated damage/entity/profile ops through shared owners.
- **P3 — client presentation API**: local skybox/VFX/UI only.
- **P4 — sharing/approval**: signed revision approval and `unapproved` behavior.

## Decision log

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
- 2026-12-04 — Keep the first Luau execution surface as a sandboxed,
  game-generation-owned terminal harness with no engine bindings. Rationale:
  exercise the pinned compiler and VM inside `mimita.exe` before exposing
  gameplay capabilities; cap source, VM memory, and VM safepoints. This is a
  dependency/runtime proof stage, not the requested full code editor or world
  scripting feature. Context `ctx-5762bdd1075c`, issue `issue-5534074d9309`.
- 2026-12-04 — P0 harness built and exercised in generation 1030. Evidence:
  successful arithmetic execution, malformed-source rejection, and an
  infinite-loop interruption event in pinned run `20261204_174051`; build
  `game-dll-20261204T173050798662Z-31ca4c`; proof
  `task-proof-f063b20b7621`. This resolves build and basic execution only; it
  does not pass sandbox/API, editor, state-transfer, or Creator Studio
  workload gates. Context `ctx-5762bdd1075c`, issue
  `issue-5534074d9309`.
- 2026-12-07 — Keep performance-critical mechanisms in C++ and expose
  reviewed, versioned operations to Luau for NPC policy, weapon composition,
  and authored effects. Use event-triggered source reload and safe-boundary
  activation; JSON remains the owner for ordinary numeric tuning. New native
  operations need a C++ build; edits using registered operations need bytecode
  compilation only. Context `ctx-f83b660f8d0a`, issue
  `issue-5534074d9309`. This is desired behavior; gameplay bindings and live
  reload remain unproven.
