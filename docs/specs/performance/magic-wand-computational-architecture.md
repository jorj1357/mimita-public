// 2026-11-28
/* purpose
* describe the ideal MiMITA computation, memory, threading, build, and
* instrumentation architecture as if time, money, and hardware were unlimited
* give every optimization a target to aim at instead of a local workaround
* record which ideal claims are hypotheses that agents MUST falsify or confirm
* this file DOES NOT describe current implementation state or effort estimates
* this file DOES NOT claim any runtime proof for the target
*/

# Magic-wand computational architecture

**Status:** Target architecture (desired behavior contract). Written under the
magic-wand rule of `docs/specs/dev-loop/spec-authoring.md`: this is the finished
world, not the current one.

## Long-horizon actor-scale aspiration — 2026-11-30

The aspirational scale goal is one million concurrent actors (human players and
NPCs) in one server-authoritative logical session while sustaining 240 FPS on
clients and 60 Hz authoritative simulation. This is not current evidence or a
settled topology decision. “One server” may mean one logical session or one
process; the human/NPC mix and required hardware envelope also remain open.
See `issue-ac8e7ff695f5`.

Keep these proposals as hypotheses to measure, not implementation direction:
serverless ownership, client-owned simulation, aggressive visibility culling,
one process per world region, multiple MiMITA server processes coordinating a
shared world, a clock-only coordinator, and compact per-tick actor inputs.
Measure server and client costs, network bytes/rates, authority failures,
latency, and recovery under the same workload before selecting among them.
Network-time fairness and hit ordering remain owned by the contact/networking
specs; do not infer event order by subtracting observed RTT.

The current low-work method remains: measure the first over-budget owner,
change one bounded slice, and compare pinned before/after evidence. A million
actor aspiration does not waive the current frame/tick budgets or establish
that a proposed distribution method can meet them.

## Audience and authority

Every MiMITA engineer and agent. It defers to:

- `docs/specs/performance/performance.md` for frame/tick budgets;
- `docs/specs/dev-loop/system-resource-measurement.md` for measurement rules;
- `docs/specs/dev-loop/build-preflight-and-admission.md` for the check ladder;
- `docs/specs/movement/movement.md` and the networking specs for semantics.

Where this spec and a domain spec disagree about *behavior*, the domain spec
wins. This spec owns *how computation is organized*, not what the game does.

## Model

MiMITA MUST be a network of **owners that only run when their inputs change**.

```text
world state        one authoritative copy, fixed 60 Hz
information        produced once, shared by reference, never recomputed per reader
work               admitted by a budget, not by a loop
threads            a small fixed set, each named, owned, budgeted, and stoppable
configuration      compiled data, validated before runtime, reloaded by value
evidence           produced by the runtime itself, machine-readable, always on
builds             one sealed snapshot, checked before it compiles
```

The vocabulary is intentional:

- **Owner** — the single place allowed to compute a fact (contact geometry,
  visibility, navigation, damage, snapshot deltas).
- **Producer / consumer** — a computation is produced once per tick and consumed
  by every reader; readers MUST NOT re-derive it.
- **Budget** — a hard time share for a subsystem inside a tick or frame.
- **Admission** — the gate that decides whether work may start at all.

## Invariants

1. **Idle means idle.** A subsystem with no changed input MUST NOT execute
   per-tick work. An empty server MUST approach zero CPU, not "a fixed cost".
2. **One producer per fact.** Perception, pathfinding, contact, visibility, and
   snapshot deltas each have exactly one producer per tick. N readers MUST NOT
   produce N copies.
3. **Budgets are hard.** Every subsystem has a per-tick budget. Work over budget
   MUST be deferred to a later tick, never run into the next one.
4. **Threads are finite and named.** The process thread set is fixed at startup
   or at a *single* well-defined lifecycle event. Every thread MUST have a name
   and role visible to the OS, a documented shutdown path, and MUST emit a stop
   record. A generation reload MUST NOT increase the thread count.
5. **Configuration is data, not I/O.** Runtime MUST NOT parse JSON, stat files,
   or walk directories in a frame or tick. Configuration is compiled to a
   binary form, validated on load, and swapped by value on change.
6. **No work per frame that could be per event.** File watching, socket polling,
   and timers are event-driven or budgeted; no frame-rate-multiplied polling.
7. **Measurement is part of the architecture.** Every thread, every budget, and
   every build attempt produces machine-readable evidence with UTC bounds.
   A claim without an event or a measurement is not evidence.
8. **Failures are early and classified.** A build or a runtime failure MUST be
   detected at the cheapest possible stage and recorded with a class.
9. **Determinism is preserved.** Fixed-step simulation, replayable inputs, and
   stable state hashes across identical runs.
10. **One concept, one owner.** No duplicate packet, handler, formula, buffer, or
    watcher. A second implementation is a defect, not a variant.

## Behavior

### Tick and frame

- The authoritative simulation runs at a fixed 60 Hz on one sim thread.
- A tick is a **budgeted schedule**: admission → producers in dependency order →
  consumers → snapshots → idle.
- The render frame is independent and capped. Rendering MUST NOT be the price of
  an idle menu; a hidden or minimized client MUST drop to a low-rate frame.
- Sub-stepping (for example 120 Hz vehicle physics) MUST be a property of the
  owner that needs it, with its own budget, not a global multiplier.

### Sparse activity

- Entities, NPCs, and systems have an **activity state**: active, watching,
  asleep. Sleep is the default.
- Waking is caused by an event (damage, proximity, objective change, input) or a
  timer, never by polling the whole world.
- Dense combat MAY run everything; sparse patrol MUST run almost nothing. The
  same code path serves both, selected by measured activity, not by mode hacks.

### Information sharing

- Perception: one spatial index updated once per tick; NPCs read it.
- Navigation: one path per (start cell, goal cell, navmesh revision) shared by
  every actor with the same need.
- Collision: one broadphase result per tick per query shape class; no per-actor
  triangle gathering.
- Rendering: one visibility set per view; no per-object CPU culling loops when a
  GPU path exists.

### NPCs

- One shared "brain" model per team/faction: goals, target selection, and
  commitment are computed by one owner, and individual NPCs receive a task
  (move here, hold, engage) rather than each re-deriving intent.
- Individual state remains per NPC (position, health, animation), but it MUST be
  stored contiguously and processed in batches.
- Thinking is staggered: decisions at 2-10 Hz per NPC, offset across ticks, with
  a hard total think budget per tick. Bodies still move every tick.
- Cost target: 100 NPCs MUST fit inside a small fixed share of one tick.

### Configuration

- A build step compiles every JSON config into a validated binary blob with a
  schema revision.
- Loading is a memory map plus a revision check. Reload is a value swap at a
  safe boundary.
- The only file watching in the product is one event-driven watcher that
  publishes "config revision changed"; subsystems do not stat files.

### Threads

- Startup creates a fixed set: main/render, sim, audio, IO/network, persistence,
  and a small worker pool. Each is named, budgeted, and stoppable.
- Reload replaces *data*, not threads. Any lifecycle that would create a thread
  MUST instead reuse the existing owner.
- The GL context stays owned by exactly one thread. A render-submit thread is a
  recorded Decision, not an incidental addition; GL calls from any other thread
  MUST be refused and logged.

### Work distribution — GPU, CPU workers, and the main thread

Every frame MUST assign work to the engine that does it best, so frame time is
the slowest lane rather than the sum of every lane.

- **GPU** owns throughput work: per-vertex/per-fragment transforms, skinning,
  outline passes, particles/decals, and static or instanced world geometry. The
  GPU MUST NOT own branching game logic. GPU offload is a falsifiable claim: a
  prototype MUST show a measured CPU reduction before it is adopted.
- **CPU workers** own parallel non-GL work: animation pose evaluation,
  visibility/culling preparation, asset decode, and network receive/parse and
  serialize/send.
- **The main thread** MUST only take input, run game logic, and record draw
  commands. It MUST NOT block on asset I/O, shader compilation, GPU readback, or
  file-system stat calls.
- Actor rendering MUST be batched or instanced by mesh where the actor is an
  articulated rigid-part model. Per-part, per-actor immediate draws are a defect.
- Network packet receive/parse and serialize/send MAY run off the main thread.
  All authoritative state mutation MUST apply in deterministic tick order on the
  sim thread; workers return immutable results for ordered validation.
- The fixed thread set MAY add a render-submit thread only after a pinned A/B
  shows the main lane cannot meet the frame budget with GPU and `Swap` measured.
  The thread set MUST NOT grow across a generation reload.

### Builds

- A build request seals a snapshot that already passed the check ladder
  (manifest-vs-disk, object freshness, symbol ownership, admission).
- Structural failures MUST be reported in seconds; only genuine compile errors
  MAY take a compile.
- Every attempt records a failure class, phase seconds, expected-versus-actual
  time, and the slowest translation units and headers.
- Heavy third-party code is compiled once, isolated, and cached.

### Instrumentation

- Always-on, low-overhead: named threads, per-thread CPU, per-subsystem self
  time, allocation counts, and queue depth.
- Any window MUST be exportable with UTC start/end and per-function rows, plus a
  trace consumable by Perfetto.
- Sampling MUST report its frequency, sample count, and uncertainty; instrumented
  scopes MUST report overlap honestly.

## Events and commands

The target surface, regardless of current names:

```text
thread.started / thread.stopped        name, role, os tid, creation UTC, generation
budget.window                          owner, budget ms, used ms, deferred work, ticks
activity.state                         entity/system, state, cause, wake source
config.revision.changed                old, new, changed keys, applied at tick
snapshot.delta                         bytes, entities, unchanged suppressed
build.check.passed / failed            revision, stage, owner path, seconds
build.attempt                          class, phases, expected, overrun, slowest TUs
profile.window                         thread, function, file:line, cpu_ms, samples
```

## Performance and resource rules

Initial targets; a spec target is not lowered to match current behavior.

- Idle client, minimized, 60 Hz cap: **< 0.25 logical core**.
- Idle dedicated server, no players, no NPCs: **< 0.05 logical core**.
- 19-NPC server, 60 Hz: **tick <= 5 ms**, NPC share **<= 3 ms**.
- 100-NPC server: **tick <= 8 ms**, NPC share **<= 5 ms**.
- Every rendered frame within the performance spec budget at the configured cap.
- No frame or tick performs file I/O or JSON parsing.
- Incremental build of 1-5 sources: **<= 15 s** under admission; structural
  failure **<= 2 s**; link-class failure **<= 20 s**.
- Measurement collector overhead **<= 0.25 % of whole host**.

## Migration

No big-bang rewrite. Each step MUST be independently shippable and reversible:

1. **Measure and name** — thread names, per-thread CPU, budgets, build ledger.
2. **Remove polling** — convert file watchers and config checks to one budgeted
   or event-driven owner.
3. **Add budgets** — start with a warn-only budget per subsystem, then enforce on
   the largest measured consumer.
4. **Share producers** — perception grid, path cache, collision broadphase.
5. **Tier activity** — sleep states, staggered NPC thinking, LOD bodies.
6. **Compile config** — schema → binary, mmap, safe-point swap.
7. **Isolate heavy third-party units** — miniaudio, character/triangulation libs,
   PCH per heavy header.
8. **Consider a thinner reload boundary** — data/script modules instead of a
   whole-game DLL, only if measured edit-to-visible latency justifies it.

Each step MUST be preceded by a falsifiable hypothesis and followed by a pinned
before/after measurement per `docs/workflows/measurement-hypothesis-driven-improvement.md`.

## Falsifiable claims and open questions (agents MUST debate these)

This spec states a target; the *reasoning* behind each choice is a hypothesis.
Agents MUST challenge these in the linked issues with measurements, not opinion.
A claim that is falsified changes the implementation, not this target, until a
human changes the target.

| Claim | How it could be falsified |
|---|---|
| Sleep/event-driven beats fixed polling for sparse activity | measure CPU and behavior at 0/1/19/67 NPCs with identical scenarios; polling wins if sleep adds cost or hurts responsiveness |
| One shared perception index beats per-NPC scans | measure N=1 vs N=19 vs N=67; per-NPC wins if sharing costs more than it saves at small N |
| A shared team brain with per-NPC task assignment beats per-NPC utility AI | measure CPU and behavior parity (TTK, objective completion, stuck rate) |
| Staggered thinking at 2-10 Hz preserves behavior | measure reaction latency and outcomes against 60 Hz thinking |
| Tiered bodies (no per-tick collision for distant actors) preserve correctness | compare server/client divergence and hit outcomes |
| Compiled configs remove measurable per-frame cost | A/B the frame/tick profile with JSON polling restored |
| Release `-O2` is 2-4x on this codebase | pinned build A/B on identical scenarios |
| Sub-15 s incremental builds are achievable under admission | 10 consecutive 1-5 source builds, all under budget |
| Removing the whole-game DLL boundary is worth the migration | measure edit-to-visible latency and CPU with a data/script module prototype |
| GPU-driven rendering is required at the target frame budget | measure CPU render time at the cap before/after a prototype |

Open questions the spec deliberately does not answer:

- Is one sim thread plus a job graph better than two cooperating sim threads for
  this workload? (Measure.)
- Does the server need a fixed 60 Hz tick for inactive systems, or can the tick
  rate itself adapt while keeping determinism?
- What is the correct interaction between interest management and authoritative
  hit validation?

## Acceptance

Observable facts that must become true:

- An empty dedicated server's journal shows **no per-tick work for idle
  subsystems** and its process CPU stays under the idle budget for 10 minutes.
- A generation reload keeps the process thread count constant, and every
  replaced owner emits its `thread.stopped`/owner-stop record.
- A client with no gameplay activity, capped at 60 Hz, stays under the idle
  client budget while visible and minimized.
- A 19-NPC server emits a `budget.window` showing tick <= 5 ms and NPC <= 3 ms.
- A profile window names every hot thread and every function above a threshold,
  with UTC bounds and sampling uncertainty.
- A structural build failure appears in the ledger with a class and a
  time-to-fail <= 2 s; an incremental build of 1-5 sources is <= 15 s.

## Non-goals

- Does not choose a programming language, compiler, or vendor.
- Does not prescribe class names, file layout, or a specific ECS library.
- Does not promise a date, effort, or staffing level.
- Does not decide gameplay semantics; domain specs own those.
- Does not permit disabling features to meet a budget.

## Decision log

- 2026-12-06 — Frame work is distributed by lane: GPU for throughput, CPU
  workers for parallel non-GL work, and the main thread only records commands.
  Rationale: run `20261205_235042` measured ~10-16 ms of main-thread CPU against
  a 4.167 ms gate while the GPU was ~1 ms idle, and one thread was both the
  renderer and the game loop. Context: `ctx-a3f94c7c9b85`,
  `ctx-23ee46f5b779`.
- 2026-12-06 — GL stays on one thread; a render-submit thread is only added
  after a pinned A/B proves the main lane cannot meet the budget. Rationale: the
  host refuses GL from non-owner threads, and present/GPU is only ~1-2 ms, so
  reducing work comes first. Context: `ctx-b1a0687b22d3`.
- 2026-12-06 — Network receive/parse and serialize/send may run off the main
  thread, but authoritative state applies in deterministic tick order on the sim
  thread. Rationale: preserve determinism while removing socket work from the
  frame. Context: `ctx-9bb848f71f7c`.
- 2026-12-06 — Actor rendering MUST be instanced/batched by mesh for rigid-part
  actors. Rationale: per-part per-actor draws dominated the client frame cost.
  Context: `ctx-a3f94c7c9b85`, `ctx-0211b4e410ad`.
