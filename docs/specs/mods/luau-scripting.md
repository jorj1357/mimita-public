# Luau world scripting (DRAFT — human-gated)

Status: **DRAFT — design only. No interpreter, API, or script execution is
authorized. A human must approve the direction before implementation.**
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

Luau is the intended interpreter candidate. This spec defines the **sandbox,
capability, API, ordering, budgets, failure isolation, and evidence** so a
future implementation has a contract. It does not embed an interpreter.

## Scope / does not

Does:

- define server and client script contexts and their lifecycles;
- define the exposed API surface and its capability manifest;
- define trigger volumes and fixed-tick event delivery;
- define load/validate/reload/disable behavior and failure isolation;
- define memory/instruction/time budgets and their evidence;
- define how a shared world's scripts are approved and pinned.

Does not:

- choose or implement the interpreter (open decision);
- allow network, filesystem, OS, process, environment, or secret access;
- allow a script to replace networking, collision, damage, movement, profile,
  anti-cheat, or anti-cheat-relevant authority;
- allow client scripts to grant themselves server state;
- define language teaching, a general-purpose programming environment, or a
  package manager;
- authorize any implementation before the human gate.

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

- No interpreter is embedded: `external/` has no Lua/Luau library
  (`blink`, `cr`, `flecs`, `libjuice`, `manifold`, `micropather`, `miniz`,
  `recastnavigation`, `rocketsim`, `rvo2`).
- `rpg.md` states the intent: sandboxed embedded interpreter (Luau candidate),
  server scripts authoritative, client scripts presentation-only, trigger
  volumes fire `onTouch`/`onLeave` on the server tick, downloaded/shared scripts
  run only after explicit signed approval, no network/secrets/outside writes.
- `rpg-vertical-plan.md` slice 7 is explicitly "Luau last, needs a human gate."
- World projects already forbid executing downloaded executables and keep
  packages as validated data (`world-projects.md` §3).
- The fixed 60 Hz server tick and the current network packet-size limit are hard
  constraints; scripts must not add per-frame snapshot payloads.

## Terms

- **Script**: one authored file with a manifest entry and a stable `script_id`.
- **Context**: `server` (authoritative, fixed tick) or `client` (presentation).
- **Capability manifest**: the explicit list of APIs a script may call.
- **Trigger volume**: an authored world volume that fires touch/leave/interact.
- **Op**: a queued, validated server mutation requested by a script.
- **Sandbox host**: the embedded interpreter with memory/instruction/time caps.

## Design

### Embedding and lifecycle

- The interpreter is a versioned shared library built into the game module (not
  a downloaded binary), pinned by build identity.
- On world load: read script manifests from the pinned project version, verify
  content hashes, validate source, create one sandbox per context, load in a
  deterministic order (manifest order), and run `onWorldLoad` if defined.
- On live edit: validate the new revision, then swap at a fixed-tick boundary;
  the old sandbox is destroyed after its current call returns.
- On unload/disable: call `onWorldUnload` with a bounded timeout, then destroy.
- A script that fails validation or exceeds a cap is skipped; the world still
  loads and reports one event. Scripts are never a boot dependency.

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
| `ui.notify(player, text)` | presentation hint | text-sanitized, rate-limited |
| `log.info(fmt, ...)` | bounded diagnostics | rate-limited |

Everything else (network, filesystem, OS, environment, sockets, process,
arbitrary memory, reflection into the engine) is denied and reported.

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

## History: attempts and related regressions

- The RPG plan deferred scripting to last and gated it.
- No interpreter exists; no script has ever run in MiMITA. This spec is the
  first contract and is intentionally implementation-free.

## Open decisions

1. **Interpreter**: Luau (candidate) vs Lua 5.4 vs another sandboxed language;
   requires a build/licensing/size review.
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
- [ ] Human gate recorded before any implementation phase.

## Migration phases

- **P0 — gate and harness (no gameplay)**: human approval; build a throwaway
  sandbox host with hostile-script corpus and cap tests only. Not playable.
- **P1 — read-only server API + triggers**: observe touch/leave, log, no writes.
- **P2 — server ops**: validated damage/entity/profile ops through shared owners.
- **P3 — client presentation API**: local skybox/VFX/UI only.
- **P4 — sharing/approval**: signed revision approval and `unapproved` behavior.

## Decision log

- 2026-11-29 — The Luau direction is specified as DRAFT only; implementation is
  blocked on an explicit human gate. Rationale: arbitrary code execution is a
  security boundary; the game must ship its default behavior without it.
  Context `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
