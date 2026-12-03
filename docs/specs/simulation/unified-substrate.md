# Unified substrate and emergence ladder

Status: DRAFT — for review. No implementation is authorized.
Owner: simulation.
Companions: `docs/specs/architecture/nodes-and-connections.md`,
`docs/specs/simulation/time-and-ordering.md`,
`docs/specs/simulation/quantum-inspired-and-literal-quantum-research.md`,
`docs/architecture/ecs-entity-etc/ecs.md`,
`docs/specs/networking/networking.md`,
`docs/specs/README.md`.

## Purpose

Define one substrate form and one coarse-graining law under which every level
of the game, the world, and (as a research horizon) physical reality can be
declared as an effective module with proof events. The substrate has no inherent
space or time; space, time, identity, GUI, rendering, packets, and the world are
projections of the same facts.

This spec exists so that "everything emerges from the same thing" becomes a
testable statement instead of a slogan. It does not authorize an engine rewrite,
a second runtime, or a second source of truth.

## Scope / does not

In scope:

- the substrate fact model (nodes, typed connections, attributes, provenance,
  version);
- the deterministic rule form and the logical event order;
- the emergence ladder from substrate to computation, with L0–L2 elaborated as
  implementable and L3–L9 declared as effective/horizon modules;
- the projection contract (spatial, temporal, render, GUI, audio, network);
- the graph-diff network contract and the privileged command surface;
- performance budgets and per-level proof events.

Not in scope / does not own:

- the ECS, physics, collision, packet, or dev-loop owners; this spec is an
  adapter + journal + projection layer over them;
- a literal simulation of the observable universe, literal QCD-to-biology
  derivation, or literal emergence of C++;
- literal quantum mechanics in authoritative multiplayer;
- any gameplay, protocol, ABI, or shared-authority change before this spec is
  agreed and each later phase is separately approved.

## Spec as a magic wand

This spec states desired behavior and its proof. Engineering chooses the
mechanism. If the spec is implemented 1:1, every good event is seen with the
expected fields, no bad event appears outside a defined failure path, and the
desired behavior is observed and felt. If that is untrue after a 1:1
implementation, this spec is wrong and must be amended.

## Evidence contract

Events are bounded: change-edge, sampled, or 1 Hz aggregate. They never fire per
frame or per hit. The common envelope is
`docs/specs/networking/network-event-contract.md`.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `substrate.rule.applied` | a rule fires (sampled + change-edge) | rule id, level, node/edge delta, logical tick, causal parents | a local rule fired deterministically |
| `substrate.snapshot.digest` | at declared checkpoints | tick, node count, edge count, digest, level | state is reproducible |
| `substrate.coarse_grain.consistent` | a level is promoted | source level, target level, round-trip error, tolerance | the coarse-graining square commutes |
| `field.excitation.persisted` | L1 excitation survives `T_stable` | field id, charge, lifetime, tick | L1 field behaves |
| `field.charge.conserved` | measured at a checkpoint | total charge before/after, error | L1 conservation holds |
| `particle.bound_state.stable` | L2 bound configuration persists | particle kind, mass, lifetime, tick | L2 bound states form |
| `particle.pair.created` | energy threshold crossed | pair kinds, energy in/out, tick | L2 thresholds and conservation |
| `atom.bound` | L3 atom forms | element, binding energy, tick | L3 effective rules hold |
| `molecule.bonded` | L4 molecule forms | molecule, atoms, bond energy, tick | L4 chemistry holds |
| `material.bulk_property` | L5 bulk measurement | material, property, value, tolerance | L5 continuum holds |
| `body.formed` | L6 gravitating body forms | body kind, mass, tick | L6 astrophysics holds |
| `lineage.persisted` | L7 lineage survives N generations | lineage id, generations, tick | L7 selection holds |
| `symbol.invented` | L8 agent emits a persistent symbol | agent id, symbol id, reuse count | L8 culture horizon |
| `tool.reproduced` | L9 symbol system reproduces a tool | tool id, generations, tick | L9 computation horizon |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `substrate.nondeterminism` | replay digest mismatch | input digest, output digest A, output digest B, tick | same input produced different state |
| `substrate.rule.unbounded` | a rule exceeds its declared neighborhood | rule id, observed size, budget | the rule is not local |
| `substrate.clock.wall_read` | gameplay decision reads wall time | call site, tick | hidden clock dependency |
| `substrate.rng.unseeded` | randomness without a recorded seed | rule id, tick | non-reproducible state |
| `projection.mutated_truth` | a view writes the graph | projection id, node/edge id | a view changed truth |
| `field.measurement.on_authority_path` | L1 measurement reaches multiplayer | run id, tick | literal quantum leaked into authority |
| `particle.mass.drift` | L2 mass outside tolerance | particle kind, expected, observed | L2 invariant broken |
| `particle.state.leaked` | L2 charge/energy not conserved | before, after, error | L2 conservation broken |
| `level.coarse_grain.diverged` | round-trip error exceeds tolerance | source/target level, error | levels are inconsistent |

### Accuracy indicators

- Determinism: replay digest match rate must be 100% for pinned runs.
- Conservation: per-level conserved-quantity error below the level's declared
  epsilon.
- Coarse-graining: round-trip error below the level's declared tolerance.
- Latency: rule dispatch and projection cost inside the budgets in
  "Performance budgets and evidence".
- Boundedness: no more than one event per declared change edge, and no more
  than the configured 1 Hz aggregate per subsystem.

## Current state (facts)

- Gameplay runs at a fixed 60 Hz (`src/network/simulation-constants.h`); the
  server accumulator, authoritative snapshots, and server-authoritative UDP
  already exist.
- `teleport` already exists as a console command
  (`config/command-aliases.json`, `config/tips.json`,
  `src/devtools/scenario-commands.cpp`).
- ECS migration is in progress: `EntityIdentity`, `Transform`, `Movement`,
  `Health`, `ActorLifecycle`, `Timers`
  (`docs/architecture/ecs-entity-etc/ecs.md`).
- `nodes-and-connections.md` already defines space and time as projections of
  facts, but explicitly does not authorize replacing existing owners.
- `time-and-ordering.md` T3/T4 already define event order and primitive-state
  emergence, with a toy world required first.
- `quantum-inspired-and-literal-quantum-research.md` keeps literal quantum off
  the authoritative gameplay path.
- `ROADMAP.md` prioritizes performance, the shared project format, and creator
  tools ahead of long-horizon directions; this spec is a research direction and
  must not jump that queue.

## Terms

- **Substrate**: the fact model of nodes, typed connections, attributes,
  provenance, and version. It has no inherent metric, clock, or coordinates.
- **Node**: a stable identity with a kind, typed attributes, provenance, and
  version.
- **Edge / connection**: a typed, directed relation between nodes with
  attributes, provenance, and version.
- **Rule**: a deterministic local transition over a bounded neighborhood that
  emits ordered events and/or mutations.
- **Logical tick**: a batch boundary in the event order, not a wall-clock
  instant.
- **Causal DAG**: the graph of events linked by causal-parent edges.
- **Level module**: one rung of the ladder: a primitive kind, a rule set, its
  invariants, its coarse-graining input, and its proof events.
- **Coarse-graining operator (`G_k`)**: a map from level `k` configurations to
  level `k+1` objects, defined by pattern stability over a declared timescale.
- **Projection**: a pure read-only view computed from the substrate (spatial,
  temporal, render, GUI, audio, network).
- **Materialized cache**: a typed, hot-path structure derived from the substrate
  and validated against it.

## Design

### L0 — substrate

The substrate is the only source of truth. Its form is:

```text
node
  id          stable graph id
  kind        typed kind (see level modules)
  attrs       typed key/value (may be empty)
  provenance  source authority, path/run, confidence
  version     immutable revision or content hash

edge
  from        node id
  to          node id
  kind        typed relation
  attrs       typed key/value
  provenance  source authority, confidence
  version     immutable revision or content hash

rule
  id            stable rule id
  level         owning level
  match         node/edge kinds plus attribute predicates
  neighborhood  bounded radius or edge count (declared, measured)
  guard         deterministic predicate
  emit          ordered events and/or mutations
  authority     authoritative | research
```

The working primitive is **graph rewrite**: rules match a bounded subgraph and
emit an ordered set of mutations/events. A cell-complex primitive remains an
open alternative (see "Open decisions").

#### Determinism and logical time

- Every event carries `logical_tick`, `causal_parents`, and a stable
  `tie_break`.
- The simulation consumes events in a deterministic total order derived from the
  causal DAG plus the tie-break.
- Wall time schedules input, render, and I/O only. No gameplay decision reads a
  wall clock.
- Randomness is only allowed through a seeded stream whose seed is recorded in
  the event; otherwise `substrate.rng.unseeded` fires.
- Same initial substrate plus same ordered events must reproduce the same next
  substrate. A divergence is `substrate.nondeterminism`.

#### Coarse-graining operator

For each level `k`, `G_k` maps level-`k` configurations to level-`k+1` objects:

- An object at level `k+1` is an equivalence class of level-`k` configurations
  that persists for a declared `T_stable` under the level-`k` rules.
- `G_k` is the quotient that maps each stable pattern to its object node and
  records the pattern's member nodes as edges.
- Consistency is the commuting square: applying the level-`k+1` rules to the
  image and then coarsening back must reproduce the level-`k` observables within
  the level's tolerance. Violation is `level.coarse_grain.diverged`.

The ladder is an **effective-theory ladder**: each level is its own declared
rule set, required to be consistent with the coarse-graining below it, not
literally derivable from it.

### The emergence ladder

| Level | Domain | Primitive | Effective rule form | Coarse-grains from below | Proof event | Authority |
|---|---|---|---|---|---|---|
| L0 | substrate | node + typed edge + attribute bits | local graph rewrite | — | `substrate.*` | authoritative |
| L1 | fields (optional) | amplitude / quantum-inspired cell | local reversible update + measurement policy | stable subgraphs → excitations | `field.*` | research |
| L2 | particles | bound excitation | effective QFT: conservation, decay, scattering | field excitations → particles | `particle.*` | research |
| L3 | nuclei / atoms | particle cluster + EM/QCD effective | binding rules | particles → atoms | `atom.bound` | effective |
| L4 | chemistry | atom + bond | valence / bonding | atoms → molecules | `molecule.bonded` | effective |
| L5 | materials | molecule bulk | thermo / continuum effective | molecules → materials | `material.bulk_property` | effective |
| L6 | astrophysics | mass/energy bulk | gravity / thermo | materials → bodies | `body.formed` | effective |
| L7 | life | self-replicating pattern | selection / replication | bodies → organisms | `lineage.persisted` | research |
| L8 | culture | organism + memory | learning / imitation | organisms → agents | `symbol.invented` | research |
| L9 | computation | symbol manipulation | rewrite / composition | agents → tools | `tool.reproduced` | research |

#### Level module contract

Every level declares:

```text
level_id
primitive_kind
rule_set
invariants            (conserved quantities and their tolerances)
coarse_grain_from     (G_{k-1} and T_stable)
emergent_observables
proof_events          (good and bad)
timescale
authority             (authoritative | effective | research)
cost_budget
```

A level may not be promoted to `authoritative` without its own reviewed change
and observed proof events.

#### L0 — substrate (detailed)

- Nodes and edges are the only facts; every authoritative value is a node or
  edge attribute with provenance and version.
- Rules are local and bounded; a rule that cannot declare a neighborhood budget
  is rejected (`substrate.rule.unbounded`).
- The event journal is append-only and is the replay source. Snapshots are
  projections of the journal at a logical tick.

#### L1 — fields (optional, research)

- Primitive: amplitude (complex) or quantum-inspired bit carried on nodes/edges
  of a cell complex.
- Rule: local reversible update; an explicit measurement/decoherence policy
  decides when an excitation is promoted to an L2 event.
- Authority: research only. L1 must never run on the 60 Hz authoritative path
  (`field.measurement.on_authority_path`).
- Proof: excitation persistence, interference, and conservation of charge.
- Open: whether L1 uses amplitudes or quantum-inspired bits; the default for
  the first toy is quantum-inspired bits, with literal amplitudes as a separate
  research branch.

#### L2 — particles (detailed)

- A particle is a persistent bound configuration of L1 (or, when L1 is absent,
  a persistent L0 pattern) detected by a pattern rule.
- Effective rules: charge/energy/momentum conservation in the spatial
  projection, decay thresholds, and scattering.
- Proof: `particle.bound_state.stable`, `particle.pair.created`, conservation
  accuracy. Violations fire `particle.mass.drift` or `particle.state.leaked`.

#### L3–L9 — declared modules

- **L3 atoms:** bound particle clusters under effective EM/QCD rules; proof
  `atom.bound`; element identity is a stable attribute.
- **L4 chemistry:** atoms bond by valence rules; proof `molecule.bonded`;
  elements are stable atom classes.
- **L5 materials:** molecule bulk under thermo/continuum rules; proof
  `material.bulk_property` (water, gold, solids).
- **L6 astrophysics:** mass/energy bulk under gravity/thermo; proof
  `body.formed` (stars, planets, earth).
- **L7 life:** self-replicating patterns under selection/replication; proof
  `lineage.persisted` (cells, organisms, evolution).
- **L8 culture:** organisms with memory under learning/imitation; proof
  `symbol.invented` (language, tools).
- **L9 computation:** symbol systems under rewrite/composition; proof
  `tool.reproduced`. The "repo mirror in an alternate universe" is a horizon
  target; the minimal acceptance is that a symbol system reproduces one
  persistent tool across generations, not a literal C++ toolchain.

These modules are declared now so the substrate is designed to host them. They
are not implemented or authorized by this spec.

### Projections

Every projection is a pure read-only function `P(subgraph, parameters) -> view`:

- **Spatial:** maps `located_at` / transform attributes to positions; feeds
  physics and collision; writes contacts back as edges.
- **Temporal:** maps causal edges and `logical_tick` to a timeline.
- **Render:** maps asset attributes to models, materials, and the skybox.
- **GUI:** maps node trees to HUD and menus.
- **Audio:** maps audio attributes to sounds.
- **Network:** maps graph diffs to packets.

A projection declares which node/edge kinds it shows, which attributes map to
which dimension, its layout algorithm, and whether layout is deterministic.
Switching or rendering a projection must never mutate the substrate
(`projection.mutated_truth`).

### Materialized caches

Hot systems (physics, render, network) do not query the general graph per frame
or per collision. They read typed, structure-of-arrays caches that are derived
from the substrate and validated against it:

- a cache declares the facts it materializes and their version;
- a validation digest mismatch triggers a rebuild from the journal;
- a cache may not hold state that has no substrate fact (one source of truth);
- cache rebuild cost is measured and budgeted.

### Ordering, authority, and ownership

- The server is authoritative; clients apply graph diffs and reconcile.
- All authoritative state changes enter the journal in logical-tick order.
- One fact has one owner; projections and caches are derived, never competing.
- A rule that changes behavior, protocol, or authority follows the normal spec
  and human-review path; a view change does not.
- Existing ECS, physics, collision, packet, and dev-loop owners remain
  authoritative for their internals.

## Failure modes

| Failure | Detection | Recovery |
|---|---|---|
| Nondeterministic replay | `substrate.nondeterminism` | reject the run, quarantine the divergent rule, rebuild from journal |
| Unbounded rule | `substrate.rule.unbounded` | reject the rule, require a declared neighborhood |
| Hidden wall clock | `substrate.clock.wall_read` | remove the read, pass logical tick explicitly |
| Unseeded randomness | `substrate.rng.unseeded` | record the seed or forbid the rule |
| Projection mutation | `projection.mutated_truth` | reject the write, treat view as read-only |
| Quantum on authority path | `field.measurement.on_authority_path` | disable the L1 module for that run |
| Level invariant drift | `particle.*`, `level.coarse_grain.diverged` | demote the level module to research, rebuild |
| Tick budget overrun | measured postmortem | reduce cache rebuilds / batch graph ops |

## Performance budgets and evidence

- Server: at or better than 16.667 ms per tick for 99.99% of ticks.
- Client: at or better than 4.167 ms per rendered frame.
- The substrate is the semantic source and journal, not a hot-loop query
  engine. Graph operations are batched; no per-collision or per-frame traversal.
- Measurement: `devscripts/measure-events.py` over pinned runs, with the
  persisted report quoted in the acceptance section. Journals are pruned, so the
  persisted numbers are the durable evidence.
- A level or projection that exceeds its declared `cost_budget` is demoted to
  research until it meets budget.

## Acceptance

The spec is implemented when, for each migration phase, the pinned runtime
evidence in this section shows:

- every good event for that phase with the expected fields;
- no bad event outside the defined failure paths;
- the accuracy indicators within their tolerances;
- the behavior observed and felt, recorded as runtime evidence rather than a
  build claim.

A phase that compiles but has no journal evidence is not accepted.

## History: attempts and related regressions

- **Rejected: literal reduction from below.** Deriving every level by brute
  simulation of the level beneath is not buildable at universe scale and is not
  how effective theories work. The effective-theory ladder is the agreed
  alternative (Decision log, 2026-12-02).
- **Rejected: graph query on the hot path.** Querying a general graph per
  collision or per frame violates the tick budget; typed materialized caches
  derived from the substrate are the agreed alternative.
- **Rejected: literal quantum in authoritative gameplay.** Measurement and
  decoherence do not map cleanly to server authority, rollback, or replay
  (`quantum-inspired-and-literal-quantum-research.md`).
- **Related:** `docs/regressions/README.md`; the dev-loop link-loss regression
  is unrelated to this spec but governs how build evidence is recorded.

## Open decisions

1. **L0 primitive.** Graph rewrite is the working choice; a cell complex is the
   alternative. Decide before M1.
2. **L1 representation.** Quantum-inspired bits (default for the first toy) vs
   literal amplitudes (separate research branch). Decide before M2.
3. **Graph-diff snapshot encoding.** A new generic fact packet vs extending
   `src/network/schema/`. Decide before M3 and get the packet owner's review.
4. **Admin authority model.** Which actors may invoke privileged rules, and how
   it is audited. Decide before M6.
5. **Level timescales.** The declared `T_stable` and tolerances for each level.
   Decide per level as it is promoted from research.

These open decisions block calling the spec `AGREED`, not reading it or
implementing a later phase.

## Review checklist

- `docs/specs/architecture/nodes-and-connections.md` — graph ontology and
  projection rules.
- `docs/specs/simulation/time-and-ordering.md` — event order, T3/T4 toy-first.
- `docs/specs/simulation/quantum-inspired-and-literal-quantum-research.md` —
  quantum boundary.
- `docs/architecture/ecs-entity-etc/ecs.md` — primitive-state container.
- `docs/specs/networking/networking.md` and
  `docs/specs/networking/network-event-contract.md` — snapshot and event
  envelope.
- `docs/specs/README.md` — template and proof contract.
- `AGENTS.md` gates 0, 0b, 0d, 0e — build authority, coordination, generic
  owners, spec-first.
- `src/network/schema/` — packet schemas for the M3 diff encoding.
- `src/network/server.cpp`, `src/gamemode/`, `src/vehicles/`,
  `src/physics/constraints/` — owners touched by later phases.

## Migration phases

Each phase is independently buildable and provable. No phase starts before the
previous phase's acceptance evidence exists.

- **M0 — Spec agreed.** This document reviewed; every open decision that blocks
  a phase is resolved. No code.
- **M1 — L0 headless toy.** Minimal substrate and rules; one seed produces a
  traceable causal chain; determinism digest matches; within budget. No network,
  no render.
- **M2 — L1/L2 toy.** Optional L1 field module (quantum-inspired by default) and
  the L2 particle module; demonstrate `G_0 → G_1 → G_2` consistency.
- **M3 — Duel vertical slice.** A 1v1 Duel rule set on the existing server;
  snapshots for duel entities are graph diffs (generic fact packet) while legacy
  packets carry the rest. Prove with two clients, a journal chain, and latency
  numbers.
- **M4 — Projections.** Render, GUI, skybox, and weapon models read through
  substrate asset nodes; the renderer is unchanged, only addressing/derivation.
- **M5 — Composites.** A car is a chassis node with `part_of` / `constrains`
  edges to wheels and parts plus one assembly rule; prove the car drives.
- **M6 — Admin powers.** `teleport` is routed through the substrate;
  `telekinesis` is added as a privileged rule that applies an impulse to a
  target node within range and authority. Both emit substrate events.
- **M7+ — L3–L9 research modules.** Declared effective/horizon modules,
  non-authoritative, each with its own later spec slice and proof events.

## Decision log

### 2026-12-02 — Effective-theory ladder
Decision: Levels are declared effective modules consistent with the
coarse-graining below them; no literal reduction from below is required.
Rationale: literal reduction is not buildable at universe scale and does not
match how effective theories work.
Evidence/context: user selection this session.
Agreed by: user (pending owner review).

### 2026-12-02 — Full ladder, L0–L2 detailed
Decision: This spec defines the full L0–L9 target; only L0–L2 are elaborated as
implementable, with L3–L9 declared effective/horizon modules.
Rationale: keeps the ambition visible without authorizing unproven levels.
Evidence/context: user selection this session.
Agreed by: user (pending owner review).

### 2026-12-02 — Spec-only milestone
Decision: The first milestone is this spec; no code is written until it is
reviewed and agreed.
Rationale: gate 0e requires an agreed spec before multi-pass, cross-owner work.
Evidence/context: user selection this session.
Agreed by: user.
