# Relational universe emergence research

Status: DRAFT — for review. No implementation is authorized.
Owner: research specification; implementation owners are assigned per phase.
Companions: [Nodes and connections](../architecture/nodes-and-connections.md),
[Time and ordering](time-and-ordering.md), [Quantum-inspired primitives and
literal-quantum research](quantum-inspired-and-literal-quantum-research.md),
and the [emergent-structure research reference](../../gold/2026-11-23-one-brain-emergent-fields-research-reference.md).

## Purpose

Specify the long-range research target: begin with nodes and connections and
investigate whether explicit local rules over those relations can support
successive, evidence-backed descriptions of spacetime, field-like behavior,
excitations, particles, chemistry, stars and other large structures, life,
evolution, humans, intelligence, and AI. The aspirational endpoint is a model
that can reproduce an observable slice of the universe, including a recorded
slice of the user's present activity, with stated accuracy and limitations.

The aim is not to declare this chain true in advance. Every arrow is a separate
hypothesis. A stage earns the right to support the next only after its own
tests pass and independent runs can reproduce the evidence.

## Scope / does not

This spec owns the proposed experimental research program and its claim
standard. It does not replace MiMITA's ECS, movement, collision, networking,
or simulation clock. It does not assert that current code derives geometry,
fields, particles, life, intelligence, or AI from a graph. It does not specify
a proven theory of quantum gravity, particle physics, abiogenesis, evolution,
consciousness, or cosmology.

The first implementation target is a bounded Python research toy. Production
MiMITA gameplay may consume a separately specified projection only after its
own owners review it. A playable FPS made from a graph can be a useful game
prototype without being evidence that physical space emerged.

## Spec as a magic wand

The desired outcome is the strongest model the experiments can support, even
if it requires substantial engineering. The observable contract below takes
priority over a convenient implementation. It does not waive scientific
standards: a visually convincing scene or fluent AI explanation is not proof.

## Evidence contract

Every run is reproducible from its primitive-state hash, rule/version,
scheduler, seed, experiment manifest, and software revision. A run writes a
bounded append-only `events.jsonl` stream and a final summary. No run silently
discards null, failed, or contradictory outcomes.

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `experiment.started` | A run begins | experiment_id, model_version, rule_hash, seed, scheduler, initial_state_hash, manifest_hash | The exact experiment can be named and replayed |
| `rewrite.applied` | A local relation rewrite commits | event_id, rule_hash, consumed_relations, produced_relations, causal_parents | The state change and its causal dependencies are explicit |
| `measurement.completed` | A declared measurement finishes | observable, value, units, uncertainty, sample_count, method_version, input_state_hash | A claim is tied to a defined measurement |
| `claim.comparison` | A candidate is compared to a reference or baseline | claim_id, reference_id, metric, candidate_value, reference_value, error, bound, pass | Similarity or disagreement is quantitative |
| `replication.completed` | Independent reruns finish | candidate_id, run_count, seeds, between_run_spread, scheduler_spread | The result recurs across the declared runs |
| `stage.gate_decided` | A stage gate is evaluated | stage, decision, passed_checks, failed_checks, evidence_refs, reviewer | Progression is explicit and auditable |
| `projection.generated` | A graph is rendered in 2D/3D or gameplay | projection_id, algorithm, parameters_hash, source_state_hash, hidden_facts, residual | The rendered view is distinguishable from primitive facts |

### Bad events

| Event | When | Required fields | Means |
|---|---|---|---|
| `experiment.nonreproducible` | Same pinned inputs yield materially different claimed results | input_hash, runs, metric_spread, threshold | Determinism or statistical repeatability failed |
| `claim.reference_mismatch` | A claimed result misses its declared reference bound | claim_id, metric, error, allowed_error | The claim is not supported at the stated accuracy |
| `projection.fact_mutation` | Rendering or embedding changes primitive relations | source_hash_before, source_hash_after, projection_id | A view incorrectly changed the model |
| `stage.skipped` | A later layer is claimed without its prerequisite gate | claimed_stage, missing_gates, claim_id | The inference chain is unsupported |
| `experiment.budget_exceeded` | A declared resource bound is exceeded | budget_name, limit, observed, phase | The experiment cannot meet its declared execution budget |

### Accuracy indicators

Each research phase must predeclare numeric thresholds appropriate to its
observable, reference data, and scale before candidate results are inspected.
Record error and uncertainty, scale range, sample count, cross-seed and
cross-scheduler variance, held-out prediction accuracy, and resource use.
Thresholds are not universal constants. Unknown thresholds keep the phase in
`DRAFT`; they must not be invented after seeing a favorable result.

## Current state / facts

- The project has a graph-only Python toy with adjacency, local rewrite rules,
  causal-parent event logging, presets, and batch runs. Its 3D layout is a
  display projection.
- A prior 32-run toy batch found recurring simple motifs. This shows those
  motifs recur under those finite rules; it does not establish physical space,
  fields, or elapsed time.
- The attached research note reports early graph-dimension estimates, but its
  candidate estimates drift with graph growth or show high scheduler
  sensitivity and hubs. It explicitly treats these as exploratory results.
- The existing project architecture spec for nodes and connections concerns a
  common representation and projections for project/game knowledge. This new
  research spec concerns a hypothetical generative substrate. The two must not
  be conflated.
- MiMITA gameplay movement and collision have existing owners and a fixed-step
  contract. A toy may compare against these systems, but must not duplicate or
  silently replace them.

## Terms

- **Primitive relation model:** a finite set or multiset of relations among
  opaque node identities. Nodes have no inherent coordinates, dimensions,
  direction, clock, mass, energy, field value, or object label.
- **Rewrite rule:** an externally specified local transformation from a
  matching relation pattern to another relation pattern. It is an experimental
  law applied to the primitive model, not a property proven to have appeared
  from nothing.
- **Event:** one committed rewrite. Causal-parent links record which earlier
  events enabled or supplied its inputs. Unrelated events need not have an
  ordering relation.
- **Projection:** a derived view or effective description, such as a 3D
  embedding, field value, particle label, or game collision scene. It cannot
  mutate primitive relations unless an explicit rewrite does so.
- **Emergence claim:** a defined higher-level pattern or law that can be
  measured, reproduced, and used to predict outcomes not used to define it.
- **Mirror model:** a model whose predictions match a declared, held-out set of
  observations within published error bounds. It is not asserted to be the
  same universe or to establish subjective identity.

## Design

### Primitive starting contract

The smallest research branch starts with opaque nodes and untyped, undirected
connections only. Node identifiers are bookkeeping handles. No spatial,
temporal, physical, or semantic meaning may be inferred from identifier order,
memory layout, display position, or file order.

Candidate rewrite rules live in a versioned experiment manifest, outside the
primitive graph. Humans and AI may propose rules. The runner validates a rule
against a bounded rule language, then records the exact rule and execution
parameters. This makes the claim precise: the research tests what a stated
relational law produces; it does not claim that the law itself came from no
assumptions.

The canonical event history is a causal DAG of committed rewrites. A wall
clock or event-log append order may schedule and record computation, but it
does not add elapsed physical time to the model. If a later phase proposes a
duration, it must derive and validate that duration as an effective quantity.

### Evidence ladder

Each row is a separate gate. Passing one does not imply later rows.

| Stage | Question | Required evidence before advancing |
|---|---|---|
| 0. Reproducible relations | Can runs apply declared local rewrites and replay causality? | Same pinned model, rule, seed, scheduler, and event order reproduce the same relation states; disjoint event reorderings are tested for equivalent outcomes |
| 1. Persistent patterns | Do recognizable subgraphs recur and survive rewrites? | Canonical pattern identity, survival curves, recurrence across independent starts, and negative/control rules |
| 2. Intrinsic geometry | Can graph relations support a useful distance and dimension without coordinates in the primitive state? | Calibrated estimators on hidden 2D/3D controls; candidate passes multiple independent observables, scale checks, held-out predictions, and seed/scheduler robustness |
| 3. Spacetime behavior | Can causal order and intrinsic geometry jointly recover a stable effective spacetime description? | Order and geometry estimators agree with blinded references under stated transformations; causal propagation tests recover bounded effective speeds without a fundamental global tick |
| 4. Field-like behavior | Do local relational changes produce stable, spatially distributed values or waves described by a field model? | Define the effective field observable and competing models first; measure convergence across graph resolutions, locality, symmetry, stability, and held-out predictions against references |
| 5. Excitations and particles | Do localized patterns persist, move, scatter, bind, and carry reproducible invariants? | Pattern identity survives background changes; movement and collision are defined in intrinsic observables; repeated interactions yield measured invariants and counterexamples |
| 6. Particle physics / quarks | Can candidate excitations reproduce a declared particle model, including required composite and interaction behavior? | Compare predicted spectra, charges, interaction outcomes, and scale behavior to a named reference dataset/model; distinguish fitted from predicted values |
| 7. Atoms and elements | Can higher-level patterns reproduce nuclei, electrons, stable atoms, and element identity? | Recover held-out stability, spectra, transition, and abundance observables within declared bounds; element identity must be tied to a tested effective invariant, not a label added by the renderer |
| 8. Molecules and chemistry | Can atomic patterns combine into stable molecules and chemical reactions? | Predict held-out molecular structures, bond behavior, reaction pathways, energy differences, and rates within declared model limits |
| 9. Stars and large structures | Can the same validated layers support gravity-like aggregation, stellar evolution, and element production? | Match independent observational or validated simulation references across scales; document approximations and conservation/error budgets |
| 10. Life and evolution | Can chemistry produce persistent, reproducing, variable systems subject to selection? | Define operational tests for replication, heredity, variation, metabolism/energy flow, and evolution; demonstrate open-ended novelty against controls without hand-coded organisms |
| 11. Humans, intelligence, and AI | Can the model support nervous systems, learning, social/cultural accumulation, tools, computers, and AI? | Define tasks and causal histories, compare to independent behavioral/computational references, and show predictive transfer beyond training observations |
| 12. Mirror slice | Can a bounded model reproduce and predict a selected real-world interval, potentially including the user's current activity? | Explicit observation boundary, data permissions, held-out events, prediction/error bounds, intervention protocol, and independent review; do not equate behavioral match with consciousness or personal identity |

The chain is not assumed to be a single simple sequence. For example, stars
and gravity-like structure may participate in producing elements; elements
are atom types distinguished by validated properties; atoms can form
molecules; and life requires additional conditions beyond the presence of
molecules. The experiment graph records dependencies and alternate paths.

### Geometry and playable projections

A 3D renderer may assign coordinates to a candidate graph for inspection. A
WASD/jump prototype may map a validated projection into floor, passage,
barrier, and collision representations. Each mapping must declare its
conventions and preserve a link from every displayed/collidable feature to its
source graph evidence.

Such a prototype proves only that a graph can drive a 3D game view. The stronger
emergence claim requires that the candidate rules produce relations from which
independent methods recover consistent 3D behavior without coordinates or a
3D grid baked into the rules or starting state. MiMITA collision reuse belongs
to the existing movement/collision owners and requires a separate integration
review.

### AI-assisted experiment loop

1. A person or AI proposes a question, competing hypotheses, rule, controls,
   observables, thresholds, and a bounded manifest.
2. The runner validates and pins all inputs, then executes the requested seeds
   and rule variants.
3. `events.jsonl` records start, rewrite, measurement, comparison, failure,
   resource, and gate events with stable IDs and causal parents.
4. A summary reports counts, distributions, uncertainty, deviations, null
   results, resource use, and references to raw journals.
5. AI may summarize or propose the next discriminating experiment, but may not
   rewrite measured results, raise thresholds after seeing output, or promote
   a hypothesis to an established fact by wording alone.
6. Human review decides whether a stage claim is accepted and whether the next
   phase should proceed.

## Ordering / authority / ownership

- Primitive graph state is authoritative for each toy run. Rule manifests,
  event DAGs, measurements, and projections are separately versioned artifacts
  linked to that state.
- A committed rewrite is atomic. Its causal-parent set must refer only to
  earlier committed events in the run. Concurrent rewrites may commute only
  when their read/write relation sets are disjoint or equivalence is proven.
- JSONL line order is storage order, not global physical time. Event causality
  is represented by explicit parent links.
- No projection may add facts to the primitive graph. An explicit rewrite is
  the only route to changing it.
- Human and AI proposals are inputs, not evidence. Candidate and reviewer roles
  must be separately recorded for formal gate review.
- Existing MiMITA movement, collision, gameplay, and networking owners remain
  authoritative for production behavior.

## Failure modes

- **Non-identifiable geometry:** many incompatible embeddings fit the same
  graph. Record ambiguity and stop the geometry claim; do not pick the prettiest
  view as truth.
- **Estimator artifact:** a dimension estimate depends on one scale, estimator,
  scheduler, hub, or boundary. Add counterexamples and fail the gate.
- **Unbounded growth or collapse:** degree, graph size, event count, or memory
  exceeds the run's declared bound. Stop safely, write `experiment.budget_exceeded`,
  and preserve the partial journal.
- **Stuck rewrite system:** no rule is enabled or the event process does not
  progress. Record the terminal state and classify it as a result, not a crash.
- **Causality corruption:** missing, forward, or cross-run causal parents make
  the affected run invalid; retain it and report the invalidity.
- **Layer leap:** later-stage language appears without passing prerequisites.
  Emit `stage.skipped` and do not report the claim as achieved.
- **Reference mismatch or missing data:** keep the claim unproven; never fill
  gaps with generated observations presented as measurements.

## Performance budgets and evidence

Each run manifest declares maximum nodes/relations, events, wall-clock runtime,
memory, output size, and concurrent runs. Initial numerical limits are an open
decision to be set by the first runner spec; no universal benchmark is asserted
here. The runner must stop within those limits and preserve a final summary for
every started run. Report machine details, software revision, run seeds,
resource peaks, experiment duration, and paths to JSONL journals. Research
accuracy is not traded for throughput without a recorded change to the
experiment contract.

## Acceptance

This specification is a research direction, not a claim that any stage beyond
the current toy has passed. A phase is accepted only when:

1. Its hypotheses, alternative explanation, controls, observables, reference,
   thresholds, sample size, and stopping limits were recorded before inspecting
   candidate results.
2. All required good events exist with correct fields; no unexplained bad event
   exists; numerical indicators meet the predeclared bounds.
3. The result reproduces from pinned inputs and survives an independent attempt
   to find a counterexample or confounder.
4. A human accepts the claim wording and records the boundary of what it proves.
5. The next stage is opened only after its prerequisite gates pass or a human
   explicitly records a scoped exception as a separate hypothesis.

## History: attempts and related evidence

- The graph-only Python toy v1 and its bounded motif batch are recorded in
  [the graph-only experiment issue](../../issues/architecture/20261127-build-graph-only-nodes-and-connections-experimen-issue-f4010cef4fc0.md)
  and [its changelog](../../changelog/2026-11-27/20261127_2257-graph-only-nodes-toy-v1-gui.md).
- The user's universe-mirror research request is preserved verbatim in
  [its capability issue](../../issues/capability/20261130-specify-staged-relational-universe-emergence-res-issue-45bf4defd860.md).
- Those runs show motif recurrence for tested rules only. They do not establish
  geometry, fields, elapsed time, or physical matter.
- The attached research report's early dimension measurements are exploratory;
  scale drift, hub formation, and scheduler sensitivity reject treating a
  near-three estimate alone as a discovery.
- No full derivation from relational rules through spacetime, fields, particles,
  chemistry, life, humans, or AI is currently evidenced by this spec.

## Open decisions

1. Should the fundamental research graph be a simple undirected graph, a typed
   directed graph, a multigraph, or a hypergraph? V1 adjacency is simple and
   undirected; the broader target may require more expressive relations.
2. Which candidate rewrite language is expressive enough while remaining
   enumerable, symmetric where required, and safe for AI-generated manifests?
3. What are the first controls, reference datasets, numeric thresholds, and
   run budgets for geometry recovery?
4. How should an effective field be defined so that it is discovered from
   measured relational observables rather than inserted as a node label?
5. Which particle-physics, chemistry, astronomy, and life reference suites are
   authoritative at each later gate?
6. What is the bounded meaning of “mirror the universe” for the user's current
   activity: prediction, replay, behavioral equivalence, or another criterion?
7. What additional definition would be needed before making any claim about
   subjective identity or consciousness? This spec makes no such claim.

## Review checklist

- [ ] Compare the primitive-state boundary with
  `docs/specs/architecture/nodes-and-connections.md`.
- [ ] Compare causal order and fixed-time simulation boundaries with
  `docs/specs/simulation/time-and-ordering.md`.
- [ ] Compare field/quantum claims with
  `docs/specs/simulation/quantum-inspired-and-literal-quantum-research.md`.
- [ ] Have research owners review geometry estimators, controls, and reference
  data before any gate is called agreed.
- [ ] Have movement/collision owners review any MiMITA gameplay adapter before
  implementation.
- [ ] Verify JSONL fields against
  `docs/specs/networking/network-event-contract.md` before production logging.

## Migration phases

1. **Agree the boundary:** resolve the primitive relation type and how rules
   are authored outside the graph; no implementation change.
2. **Reproducible graph experiment runner:** specify/implement manifests,
   deterministic seeds, bounded rewrites, causal JSONL, and summaries in the
   existing Python toy.
3. **Measurement controls:** calibrate topology/distance/dimension estimators
   against hidden known-geometry controls; preserve coordinates only in the
   evaluator, never the candidate input.
4. **Candidate geometry search:** measure rule-generated graphs over seeds,
   scales, schedulers, and controls; independent review decides whether any
   candidate advances.
5. **Playable projection:** map a passing graph projection to a small 3D
   WASD/jump arena; compare collision outcomes with the MiMITA owner when
   integrated. This is gameplay evidence, not fundamental-physics proof.
6. **Field and excitation searches:** proceed only after geometry gates pass;
   define observables and model comparisons separately for each claim.
7. **Matter and chemistry:** test candidate localized excitations against
   particle, atomic, elemental, and molecular references.
8. **Stars, life, and evolution:** test multiscale structure formation,
   nucleosynthesis, replication, heredity, variation, and selection as distinct
   hypotheses.
9. **Intelligence and AI:** define held-out learning, reasoning, tool use, and
   machine-construction tasks; measure generalization and causal correspondence.
10. **Mirror slice:** choose a bounded, permitted observation window and test
    reproducible prediction or replay with explicit error and scope limits.

## Decision log

### 2026-11-30 — Treat the universe mirror as a staged research target

Decision: Record the user's target as a chain from nodes and connections
through rules, emergent fields and excitations, quarks and atomic/molecular
structure, large-scale objects and life, evolution, humans, intelligence, and
AI, with a possible bounded mirror of the user's present activity as the
long-range stretch goal. No stage is considered achieved by this declaration.

Rationale: The vision is ambitious and useful as a direction, while each
transition is an independent empirical question. Explicit gates prevent a
visualization or analogy from being mistaken for evidence.

Evidence/context: User report and linked context `ctx-519afb8bed6c` in issue
`issue-45bf4defd860`.

Agreed by: User requested the research direction; this draft records it for
review and does not authorize an implementation.
