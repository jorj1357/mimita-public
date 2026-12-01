### 2026 11 30 1921 jorj 

ok what i understand from it rigt now is

im confused kinda but 

the unviserese right now is 
fundamental is a quatnum field

fields => excitations => quarks/electorns etc => combo into atoms? => combo into atomic nucleus => into moleucles => into elemetns? => into objects stars, apple, knife, fire, life!!! => evolution natural progresses => jhumans => AI => recursive for them to find out their own method of communication => we might be able to talk to them 

also we can 

ok the other goal that started it was

how come thre is so much assumptions like
3d space
consistent 60hz tickrate
etc

why is there not 1 thing that all these things can emerge from

networking and stuff all natrually happens 
as well as collisions, phsics, etc

these all come from 1 thing naturall, emergent

i wanted to do that and find rules that recreate mimita as of right now how it is with bugs and all

itd preferably asssemble things into code files and stuff that is understadnable but 
idk

that is for later

so i want to get a 1v1 tf2 mge duel frmo it 
and it works in online 
like
me vs someone across the world, both have custom avatars, we both ahve HP, its real time, rockets do damage and have natrual effects on the world , because all of the things that u see, down to teh UI and maybe even the window and stuff is all emergent from the rules that made space and time

space tnd time is what quantum fields live in, so if we can recreate that then we can  recreate tf2 mge duels
just need general enough rules 

 so how do we do that where do we even start

 the first idea is 

a node = only info is what nodes its related to
no dimension
no size
no space
no time
no numbers i think?
no true/false 
no boolean

these might help but idk , need local rules for progatation that is what im stuck on
no node A node B node C ?
no nod e1 2 3
connection 1 conenciton 2 conncetion 3 

but not sure

ok 

well nowe we know
also cubed
if the distance it takes to get to smoe other node increses in a cubed way = reasonable to assume its 3d space

so like 1, 2, 4, 9, 81, 81^3, etc etc
if thats even how u do it 

so we can figuer it out theres

time

time is because
of events
or
which might be more fundametnal than nodes

but 
not sure

events might emerge from nodes like
node A connected to node B 
no time no space
its just an event that happens call that event A
for node B to connect to node D, B need to connect to C
threfore 

like 
some things cannot happen before other things

other things mihgt not relate at all

nodes all teh wa over there can connect to eachother with no relation to antthing happening over here
?

need to study other established science parpers and stuff 

ok so space = cubed distance travel
time = events that happen before other events

are we makng time or space assumptions?
space = the amount of nodes that distance ebtween nodes

but that means 
the distance between? why?
what constitutes the space ? the size of these things?

do we have to make an assumption somewhere? 
about space or time? wecant

another rule matbe i thought was
3 nodes all conencted to eac other like

A = B = C 
makes a triangle, smallest face/object 
in mimita and thenin here too 

so if all those aer connected, then 
hmm
matbe that makes 1 point?
in 3d space?

the node that last was connected to, because time and space 
things must happen befro other things
so it is a discrete event that an one of those nodes got connectd to last and formed triangel last
then

maybe that is where a rule emerges ? 

but not sure 

how to get dsitance
its the 
how much nodes u jump to get to another node
why does that mean space or distance or time? 
maybe 

the amount of connectiosn a node has = a field?
so a node with 

unlimtied connections, so a ver ver large amount but fininte
can becomem a field
chains breaking in a node = energy? or no?
any node can connec tto any other node all the time whenever it wants for any reason

node info: what other nodes its connected to, that node's ID 

maybe we can give that, so we can give specific nodes IDs 

node 1 is conect to 2 and 3 
1 = 2 = 3 thsi means triangle
1 = 2= 3 = 4 this means square
1 ...  999^^^999 this measn 
a ridiculousl large object thta has all nodes conencted within it 
but 
still a object?
a structure somehow?

so how do u get 
fields from this

if nodes have numbers inside of them, that change
e.g.

center node = 10
step
all conencted nodes get like an equal amount of it 
so like
10/8 = liek 1.2 ish 
or 10/9 bc distribute across all connected?
not sure 

# Relational universe emergence research

Status: DRAFT — for review. Scoped implementation is authorized for the
bounded randomized local-rule experiment in issue `issue-175bbdf65d06`: a
commentable rule manifest, a curated combinable rule library, reproducible
rule-pack sweeps, graph-only measurements for topology/dimension/structure/
causal propagation, and visible run summaries. All later physics and universe
mirror gates remain unapproved.
Owner: research specification; implementation owners are assigned per phase.
Companions: [Nodes and connections](../architecture/nodes-and-connections.md),
[Time and ordering](time-and-ordering.md), [Quantum-inspired primitives and
literal-quantum research](quantum-inspired-and-literal-quantum-research.md),
and the [emergent-structure research reference](../../gold/2026-11-23-one-brain-emergent-fields-research-reference.md).

## Start here: local rules in plain language

A graph is just dots and links. A **local rule** is a small instruction that
says: “When this little link pattern appears, change these nearby links in this
way.” It does not look at the whole universe or use a node's name as meaning.

For example, take this three-node chain:

```text
A — B — C
```

The toy's `close-open-path` rule recognizes the two links `A—B` and `B—C`
where `A` and `C` are not yet linked. It adds `A—C`:

```text
Before: A — B — C       After: A — B — C
                                  \_____/
```

That makes a **triangle pattern in the graph**. It does not make a physical
triangle in space. `A`, `B`, and `C` are just temporary names for whichever
nodes matched; changing all node IDs must not change the result. The rule only
needs the links in that matched neighborhood. A far-away part of the graph
does not need to be consulted or changed.

When several places match, the experiment's scheduler chooses one. Applying a
rule once is one event. If another rewrite needs a link made by that event,
the later event records the earlier event as a cause. This gives a partial
“happened before” order; it does not add a universal clock.

The toy already has small trial rules: close an open path, extend one end of an
edge with a fresh node, or remove an edge. They are examples for learning how
rewrite experiments run. They are **not known laws of nature**. Adding a
shortcut may make a graph dense; repeatedly extending edges may only grow
branches. The experiment measures those outcomes instead of calling either
rule a success in advance.

“A rule works” can mean several different things:

1. **It runs correctly:** it changes only the declared local pattern and the
   event log explains the change.
2. **It makes a repeatable pattern:** the same structural pattern appears or
   survives across many independent seeds and rule schedules.
3. **It supports geometry:** calibrated measurements recover a stable
   distance/dimension from connections alone.
4. **It models physics:** it predicts held-out physical measurements within
   declared bounds. Passing the earlier meanings does not prove this one.

The rule-search loop is deliberately small: choose one local pattern and one
rewrite; say what measurable result you expect; run it across seeds; compare
against a control and alternative rule; keep failures and null results. No
winning rule is currently known. The first experiment below checks that our
geometry measuring tool can distinguish known control graphs before we use it
to judge rule-generated graphs.

## Rule menu brainstorm: small pieces to combine

**Status: candidate rules and scoped implementation target.** The user now
authorizes a bounded v1 rule-pack sweep from this catalog. Implement only the
listed graph operations and measurements; do not add physical labels or claim
that any result is a law of nature, physical dimension, or field.

### What the current toy can run today

The GUI and command line share one graph rewrite runner. Nodes have opaque IDs
and adjacency only. Presentation layouts are display-only. Interactive runs are
bounded by a 999,999-rewrite ceiling and explicit graph caps; randomized sweeps
have the smaller aggregate budget declared below. The
versioned catalog `local-rule-catalog-v1` contains 16 declarative cards plus a
separate one-shot genesis rule. Supported triggers include empty graph, node,
edge, leaf edge, open path, length-three path, and triangle. Conditions include
prime/non-prime degree. Actions include leaf growth, local linking, path/triangle
closure, edge splitting, pruning, age-based deletion, rewiring, and triangle
expansion. The runner never executes arbitrary Python supplied in a rule file.

Rule files accept legacy JSON rule lists and commentable JSONC. Each rule is
validated against the catalog vocabulary; JSON comments are stripped without
changing text inside strings. A sweep manifest freezes catalog version, exact
rule packs, pack-selection seed, per-run seeds, starting modes, scheduler,
rewrite limit, and graph caps. Replaying the manifest is the supported way for
an AI or a human to repeat a run. The GUI button and `--random-rule-sweep` CLI
option call the same runner. Each run writes append-only `events.jsonl` with
rule choices, graph changes, checkpoints, and terminal reason; the experiment
folder also saves its commentable manifest and summary.

The runner exposes 16 candidate cards, not 16 known-good rules. Rule order and
scheduler are experiment choices: `priority` fires the earliest eligible rule;
`seeded_random` selects among eligible rule matches using the run seed. Every
choice is recorded. Randomness is seeded pseudo-random sampling for
repeatability, not a claim about nature.

### Selectable rules and signed playback in the GUI

The user can open a rule-selection panel with one checkbox per catalog card.
Applying it replaces the editor's active rule list with the checked rules in
catalog order. The JSON/JSONC editor remains available, and an active run keeps
the exact rule list captured when it started. Presets save the selected rule
list and playback rate. At least one rule must be checked; a separate empty-rule
control can be defined as a later explicit experiment kind.

The Run/Pause control reads a signed finite rate multiplier. Positive values
play forward, `1.0` preserves today's 400 ms automatic cadence, fractions run
more slowly, and larger magnitudes request proportionally more rewrites while
preserving each rewrite as its own event. A zero rate pauses. Negative values
play backward through already generated rewrite events by inverting each
recorded graph delta and moving the visible cursor toward the initial graph.
They do not run rules backward or delete journal lines. Changing back to a
positive rate first replays cached future events; only at the recorded tip does
the runner generate new rewrites. Rule and graph edits apply to a new run, not
to a past point in the current run. The Step Event button applies exactly one rewrite in the direction selected by
the speed sign, making single-event inspection independent of the automatic
cadence.

The interactive run accepts a rewrite limit from 1 through 999,999. This is a
requested ceiling, not a promise that the machine can complete the full run;
node/connection caps, no eligible rule, cancellation, or resource exhaustion
are reported independently. The visible feed retains a bounded recent window;
the append-only `events.jsonl` remains the complete ordered history. High-speed
playback may coalesce UI refreshes but may not skip, combine, or reorder rewrites
in the simulation journal.

### The assumptions every rule needs

A rule cannot act until it has a match. A world with zero nodes has no node,
edge, or path match, so graph-local rules alone cannot create the first node.
That needs an explicit starting assumption:

1. **One-node seed (simplest first run):** begin with one isolated node. This
   assumes one node exists, then lets a `node -> add a connected new node`
   rule grow the graph.
2. **Empty graph plus genesis event:** begin with no nodes and explicitly let
   one special `empty -> create one node` rule fire once. This tests a different
   start assumption; “empty” is a global condition, not an ordinary local node
   pattern. The batch runner supports this as an explicit one-time genesis mode.

Adding a new node and connecting it to matched node `A` has an unambiguous
local target. Connecting two existing nodes needs a **target selector**. For
example, select a non-neighbor within two hops, the least-connected eligible
node, the oldest eligible node, or a seeded-random eligible node. Choosing
“any node anywhere” uses global information, so that rule is not strictly
local even if its trigger matches only a small neighborhood. Target scope is
part of the hypothesis and must be written down.

A “random” choice should mean seeded pseudo-randomness in this toy: record the
seed and scheduler so the exact run can be repeated. The seed changes which
eligible match is chosen; it is not evidence that the universe itself is
random. “Oldest connection” also needs a definition. A connection can point to
the event that created it, but event causality is only a partial order. If two
creation events are causally unrelated, the experiment must either use the
runner's sequence number as a bookkeeping tie-breaker or declare their age
incomparable. Neither is automatically physical time.

### Candidate single-rule cards

Each card should first be run alone against the same seed family and event
budget. Only then combine cards, because interactions can make outcomes depend
on rule priority and scheduling.

| Card | Local trigger | Proposed change | Main assumption / question |
|---|---|---|---|
| Grow a leaf | One matched node `A` | Create fresh `B`, connect `A—B` | Does repeated local growth make chains, branches, or unbounded expansion? |
| Close a wedge | `A—B` and `B—C`, with no `A—C` | Add `A—C` | Does closure create persistent triangles or just make the graph dense? This pattern/action already exists as `open_path` / `connect_ends`. |
| Cut one edge | One matched edge `A—B` | Remove `A—B` | Which selector: any seeded-random edge, oldest, newest, or an edge near a matched node? |
| Rewire an edge | A matched edge `A—B` plus eligible target `C` | Remove `A—B`; add `A—C` | Preserves edge count, but target choice may be global. What does “near” mean using hops? |
| Connect nearby non-neighbors | A node `A` and a node `C` within a declared hop radius, not already linked | Add `A—C` | Does a bounded-radius rule make local clusters or shorten graph distances? |
| Connect a sparse node | Node `A` has low degree; choose eligible non-neighbor `C` | Add `A—C` | Requires a degree threshold and target selector; compare least-degree with random. |
| Prune a crowded node | Node `A` has degree above a declared maximum | Remove one incident edge selected by a stated policy | Can a local limit stop runaway hubs without causing endless churn? |
| Prime-degree experiment | Node `A` has prime degree, or non-prime degree | Remove one incident edge, or add one connection | This is a deliberately unusual candidate, not a known principle. Define primes as integers >= 2; degrees 0 and 1 are non-prime. It may oscillate around a boundary or keep growing, so measure rather than assume stability. |

For the user's example, “if the degree is prime, break one connection” is a
condition on the **number of current neighbors** of a matched node. It still
needs a choice of which incident connection to remove. “If it is not prime,
add a connection” still needs either a new node to attach or a precise rule for
selecting an existing eligible node. If one action toggles the degree across a
prime/non-prime boundary, repeated firings may undo one another. That outcome
is useful evidence about the rule, not an error in the experiment.



### More rule cards for randomized combinations

The first cards below are compatible with the adjacency-only model. A card is
a small recipe, not a universal truth. `A`, `B`, `C`, and `D` are placeholders
for the nodes matched by a pattern; a generated node receives a fresh opaque
ID. No rule reads display coordinates.

| Family | Match / condition | Action | What it explores |
|---|---|---|---|
| Seed | Empty graph | Create one node once | Explicit genesis assumption; only way to start from no nodes |
| Grow | One node `A` | Create `X`, connect `A—X` | Branch/chain growth and event depth |
| Split | Edge `A—B` | Remove it; create `X`; add `A—X` and `X—B` | Whether local subdivision produces repeatable path structures |
| Close a triangle | Open path `A—B—C` | Add `A—C` | Clustering and short cycles |
| Close a four-cycle | Path `A—B—C—D`, endpoints unlinked | Add `A—D` | Larger loops without storing a spatial square |
| Expand a wedge | Open path `A—B—C` | Create `X`, connect `A—X` and `X—C` | A second route between two existing nodes |
| Attach by degree | Node `A`; eligible non-neighbor `C` within a declared hop radius | Add `A—C`, choosing least-degree or seeded-random `C` | Whether degree balancing or random attachment makes hubs |
| Trim a leaf | Edge `A—B`, with one endpoint degree 1 | Remove the leaf edge | Whether growth and pruning reach a bounded regime |
| Cap a hub | Node `A` with degree above threshold | Remove a selected incident edge | Whether local degree feedback limits concentration |
| Rewire locally | Edge `A—B`; choose another eligible `C` near `A` | Replace `A—B` with `A—C` | Structure change with conserved edge count |
| Prefer triangle closure | Open path with no endpoint edge | Add the missing edge | Repeatedly favors a motif family; compare against neutral scheduling |
| Prime-degree pair | Node `A` degree prime / non-prime | Remove an incident edge / add a new node or selected edge | Tests the user's proposed feedback; can oscillate or grow |
| Age-based cut | Edge with recorded creation event | Remove oldest or newest eligible edge | Tests event-order policies; runner order is not physical time |
| Degree-balanced link | Node `A` below a degree threshold; target is a nearby non-neighbor | Link `A` to the eligible node with least degree | Tests local balancing against seeded-random choice |
| Prime-triggered trim | Node `A` has prime degree >= 2 | Remove a seeded-random incident edge | Tests whether degree-triggered deletion repeats or destroys its own trigger |
| Non-prime growth | Node `A` has degree 0, 1, or composite | Add a fresh node linked to `A` | Tests whether a simple arithmetic condition creates a branching cascade |
| Edge-age rewire | Matched edge plus a local eligible target | Replace the oldest/newest incident edge | Separates age policy from target policy |

The random generator chooses distinct cards from the versioned allowlist. A
rule with no current match is explicitly recorded as a no-match event; invalid
syntax, unsupported patterns, and unsupported actions stop the run before it
starts. The current sweep samples card subsets, run seeds, and two bootstrap
strata; parameter mutation and priority-vs-random comparison remain later work. “Copy a motif,” arbitrary node deletion, multiedges, and user-supplied
Python code are outside this first bounded library.

### Random rule-pack experiment and measurement plan

There are two separate random choices and both must be recorded:

1. **Pack selection seed:** selects rule cards and allowed parameter values.
2. **Run seed:** selects eligible rule matches during one graph's event history.

For an initial sweep, sample packs of 2–4 distinct rule cards without
replacement. Run each pack over the same declared seed family and event budget.
Include single-rule controls and a no-rewrite control. Compare seeded-random
rule choice with priority order on selected packs so list order cannot hide a
card's effect. Keep every generated pack, including empty, repetitive,
explosive, invalid, and null runs. Freeze the catalog version, exact rules,
selection seed, run seed, start graph/genesis mode, scheduler, event limit,
and software revision in the manifest.

Record graph-only measures at declared event checkpoints and at run end:

- **Size and growth:** nodes, connections, connections per node, mean/maximum
degree, component count, and largest-component fraction.
- **Complex structure:** degree distribution, counts of edges/open paths/
triangles/four-cycles, cycle rank (`connections - nodes + components`), and
motif-family diversity. Report these as a vector; node count alone is not
complexity.
- **Dimension candidate:** hop-ball growth estimates over multiple declared
scale windows, with sample count and uncertainty. Use the calibrated estimator
and compare to hidden-geometry controls. A missing/unstable fit is reported as
undefined or scale-dependent, never rounded into “3D.” This is graph dimension,
not physical dimension.
- **Repeatability and persistence:** fraction of independent seeds/rule packs
where each motif family appears; its first/last event checkpoint and observed
lifetime in rewrite events; run-to-run spread; presence after later rules
change neighboring structure. Event count is the v1 duration unit.
- **Composition:** count when one rewrite creates a motif family while
consuming relations belonging to another, whether the combined motif recurs in
other runs, and how many later events preserve or extend it. Compare with
single-rule and shuffled-schedule controls.
- **Propagation-like cascades:** track causal descendants of a local rewrite,
longest causal depth, changed nodes/connections, and their maximum graph-hop
radius from the initiating match. This asks whether an edit triggers further
related edits. It is not evidence of a wave, field, or physical time; an
explicit controlled perturbation and null comparison are needed before making
a stronger propagation claim.

Keep rule-pack randomness, match randomness, scheduler variation, and initial
graph as separate experiment factors. The initial graph/genesis choice stays
pinned within each comparison; compare one-node seed and empty-plus-genesis as
different strata, not mixed samples. Stop on the declared event, node, or
connection budget and record the exact stop reason. Suggested first batch size
and numeric thresholds remain open until the runner cost and control results
are observed.

The UI and command line run the same sweep implementation. A button
starts the batch; progress identifies the current pack, seed, and event count.
Each run writes append-only `events.jsonl`; the batch writes a manifest and a
summary that links every run to its rule file and measurements. An optional
label helps humans find a run, while its default directory uses an ISO-8601 UTC
creation time. Editing a rule file during an active batch applies only to a
later batch. An AI may generate or analyze rule manifests, but the runner only
executes validated catalog entries and logs exact hashes.

#### Authorized v1 slice and acceptance

The authorized v1 slice is the following user-visible experiment, not the later
physics program:

- Provide a catalog of at least twelve declarative rule cards spanning node
  creation, edge creation/removal/rewiring, local cycle formation, degree
  conditions, genesis, and event-age selection.
- Read and write a commentable `.jsonc` manifest. Preserve legacy plain JSON
  rule lists. Invalid syntax or unknown fields are shown before a run starts.
- Generate eight rule packs by default, each with two to four distinct cards;
  run each pack over four independent run seeds and both declared bootstrap
  modes (one isolated node, and empty graph with a one-time genesis event).
  The pack seed is separate from run seeds; all can be pinned for replay.
- Default each run to 100 rewrites, sampling graph measurements at start,
  evenly spaced event checkpoints, and stop. Existing UI fields may let the
  user request a different pack count, seed count, and event limit. A batch
  must reject configurations exceeding 100,000 total rewrites or the explicit
  node/connection caps, rather than silently shrinking them.
- Show progress and a final comparison in the GUI. Provide the same operation
  through a Python command-line option. A batch folder holds the exact manifest,
  one append-only `events.jsonl` per run, and a summary that links the runs.
- All packs, seeds, bootstrap variants, stop reasons, null measurements, and
  failures are represented. Replaying a pinned manifest reproduces each
  per-run graph hash and graph-only measure exactly.
- For an interactive GUI run, the catalog checkbox panel selects the active
  rules; signed speed controls move the event cursor forward or backward, with
  zero paused and `1.0` equal to the current forward cadence. Reversing and
  replaying a recorded run restores the same graph hash at every visited cursor.
  The event ceiling accepts 1–999,999 rewrites without silently clamping.

Passing this acceptance proves only that the experiment runner samples,
executes, measures, and records the declared graph transformations. It does not
prove that any observed dimension, motif, or causal cascade is physical.

### Example of the supported commented rule-file shape

For hand editing and AI proposals, a `.jsonc` file is a better fit than
standard `.json`: JSONC permits `//` and `/* ... */` comments. The runner validates it before starting and freezes the exact rule meaning,
hash, seed, and scheduler into each run. Changing a file during a run affects
the next run only. The original file and normalized manifest are kept so prior
attempts remain inspectable.

This example shows the supported rule-card form. The sweep manifest wraps rule
packs, seeds, bootstrap modes, scheduler, and limits around these cards. The
parser also accepts the earlier compact `{id, pattern, action}` form.

```jsonc
{
  "schema_version": 1,
  "experiment": "prime-degree-rewire",
  "initial_state": {
    "kind": "one_node_seed" // Compare with an explicit empty-graph genesis run.
  },
  "random_seed": 17,
  "scheduler": {
    "rule_choice": "seeded_random", // Other candidates: priority, round_robin.
    "match_choice": "seeded_random"
  },
  "limits": {
    "max_events": 500,
    "max_nodes": 300,
    "max_connections": 900
  },
  "rules": [
    {
      "id": "grow-nonprime-degree",
      "when": {
        "match": "node",
        "where": { "degree_is_prime": false }
      },
      "do": {
        "action": "add_node_connected_to",
        "node": "A"
      }
    },
    {
      "id": "trim-prime-degree",
      "when": {
        "match": "node",
        "where": { "degree_is_prime": true }
      },
      "do": {
        "action": "remove_connection",
        "connection": {
          "touching": "A",
          "choose": "oldest_by_runner_event_order"
        }
      }
    }
  ]
}
```

This particular pair will probably create feedback and may oscillate or grow;
it is a hypothesis to test. An alternative growth rule could add a connection
to an **existing** node, but would need fields like:

```jsonc
{
  "action": "add_connection",
  "from": "A",
  "to": {
    "eligible": "not_self_or_existing_neighbor",
    "scope": "within_hops",
    "hops": 3,
    "choose": "least_degree",
    "tie_break": "seeded_random"
  }
}
```

Here `scope` changes the science: `within_hops` is bounded/local; `all_nodes`
is global. A selector with no eligible target must produce an explicit
`rewrite.skipped` reason, not silently invent a target or a connection.

### How to learn from combinations and history

A useful search sequence is: (1) one rule at a time, (2) pairs of rules, (3)
small rule packs, then (4) AI-generated variations. Keep the initial graph,
seed set, event budget, and scheduler matched when comparing one change. When
combining rules, deliberately compare priority order with seeded-random rule
selection; otherwise an early always-matching rule can hide the effect of the
rest. Save every failed, empty, explosive, repeating, and interesting run.

A future experiment file could have a human label and comments, while each run
records an immutable normalized rule snapshot, source-file hash, parent
experiment if copied, seed, scheduler, initial-state hash, event limit, and
result summary. That makes “what did we try before?” answerable without
rewriting old presets. AI may propose or mutate declarative rule files, but the
runner should accept only a bounded vocabulary of patterns, conditions,
actions, and selectors—not arbitrary Python code. The user can inspect a
proposal, validate it, and run it as a new recorded experiment.

To test the user's stability idea, measure separate things rather than one
“stable” score: how often a motif family recurs across seeds and rule packs;
how many causal rewrite events it persists; whether adding it to another
pattern reliably makes a new motif; whether those combined motifs persist;
and whether the graph stays within declared growth/density bounds. A result
that survives one rule but not another is scheduler- or rule-dependent, not a
universal stable structure. “Entropy” and “stretching out” need their own
graph-only measures; display spread or a 3D layout is not evidence of either.

## Purpose

Specify the long-range target and its first small steps: begin with nodes and
connections and investigate whether explicit local rules over those relations
can support successive, evidence-backed descriptions of spacetime,
field-like behavior, excitations, particles, chemistry, stars and other large
structures, life, evolution, humans, intelligence, and AI. The aspirational
endpoint is a 1:1 universe model that supports live editing, controllable
simulation-time advancement, computers built from in-model physical processes,
intelligent life, and a bounded replay or prediction of the user's present
activity.

The aim is not to declare this chain true in advance. Every arrow is a separate
hypothesis. A stage earns the right to support the next only after its own
tests pass and independent runs can reproduce the evidence.

The user asks that engineering planning assume unlimited time and resources.
This removes cost and schedule as reasons to shrink the desired end state. It
does not make scientific claims true by declaration: every stage still needs
evidence, and unknown standards remain open rather than being called passed.

## End goal

The target is one executable universe model whose primitive rules can produce
the structures and histories of our universe with 1:1 fidelity at every
declared level of observation. Within that model:

- fundamental relational rules produce effective spacetime and fields;
- field excitations produce particle-like behavior, including electrons and
  quark-related structures, then atoms, elements, molecules, stars, planets,
  cells, and life;
- evolving intelligent life can develop culture, science, tools, computers,
  and AI through in-model causal history rather than scripted milestone jumps;
- a user can inspect and edit the running *simulation* through a privileged
  console, including actions analogous to `fly`, while every intervention is
  recorded and replayable;
- the user can accelerate, pause, branch, or replay simulated history without
  changing the model's causal rules or silently skipping events;
- a selected universe history can reproduce and predict a bounded real
  observation record, potentially including a recorded session of the user.

“Live editable” means an authorized intervention changes the simulated state
and creates a new causal event (and, when needed, a branch) with actor, command,
target, before/after hashes, and rule/version provenance. It never means a
console command changes the physical universe outside the simulation.

“1:1” is the ideal endpoint, not an established measurable fact. A finite
proof can only support declared observations, scales, and error bounds. The
exact criterion for universal equivalence remains open. Similarly, behavior
that resembles thought is not by itself proof of subjective feeling or
experience; that gate cannot be declared passed until a defensible operational
standard is agreed.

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
| `rulepack.generated` | A candidate program is sampled from the catalog | catalog_version, pack_seed, selected_rule_ids, parameter_values, pack_hash | The random combination can be regenerated and audited |
| `rulepack.rejected` | A generated or edited pack fails validation | pack_hash, rule_id, field, reason | Invalid rules do not silently enter the sweep |
| `measurement.graph_profile.completed` | A checkpoint or final graph is measured | run_id, event_number, graph_hash, nodes, connections, degree_profile, components, motif_counts, cycle_rank | Structural changes are quantified at a named point |
| `measurement.dimension.completed` | A candidate graph has enough samples for a dimension fit | run_id, graph_hash, estimator_version, scale_windows, estimates, uncertainty, sample_count, validity | A topology-based dimension estimate includes its scale and uncertainty |
| `measurement.complexity.completed` | A graph checkpoint has topology measurements | run_id, event_number, motif_counts, degree_entropy, cycle_rank, component_profile | The graph's measured structure can be compared without one vague complexity score |
| `rulepack.run.completed` | One pack finishes its bootstrap and seed variants | pack_hash, bootstrap_mode, run_count, seed_set, stop_reasons, summary_hash | The complete variant family is accounted for |
| `measurement.recurrence.completed` | Pack/seed comparison is summarized | motif_family, present_runs, eligible_runs, recurrence_fraction, uncertainty | Recurrence is a distribution over declared experiments |
| `measurement.composition.completed` | New motifs are linked to a rewrite that combined prior local structure | event_id, input_motif_families, output_motif_families, later_preservation_events | Pattern combination and persistence are traceable to events |
| `measurement.pattern_lifetime.completed` | The motif timeline for a run is summarized | motif_family, first_event, last_event, observed_lifetime, recurrence_count | Persistence is measured in experiment events |
| `measurement.propagation.completed` | Causal descendants of a rewrite are summarized | source_event_id, descendant_count, max_causal_depth, changed_node_count, changed_connection_count, max_graph_hop_radius | Propagation-like graph/event cascades are distinguished from physical propagation || `geometry.control.completed` | A hidden-geometry control has been measured | control_dimension, graph_hash, opaque_id_seed, estimator, estimated_dimension, scale_window, sample_count | The measured value can be compared with a known control without exposing coordinates to the estimator |
| `geometry.calibration.decided` | The complete 2D/3D control batch finishes | decision, 2d_estimate, 3d_estimate, 2d_error, 3d_error, between_control_gap, seed_spread, threshold_version | The instrument passed or failed its declared calibration |
| `claim.comparison` | A candidate is compared to a reference or baseline | claim_id, reference_id, metric, candidate_value, reference_value, error, bound, pass | Similarity or disagreement is quantitative |
| `replication.completed` | Independent reruns finish | candidate_id, run_count, seeds, between_run_spread, scheduler_spread | The result recurs across the declared runs |
| `stage.gate_decided` | A stage gate is evaluated | stage, decision, passed_checks, failed_checks, evidence_refs, reviewer | Progression is explicit and auditable |
| `stage.unlocked` | A later gate becomes eligible after its prerequisite passes | prior_stage, next_stage, proof_bundle_hash, reviewer | The roadmap advances only on recorded proof |
| `projection.generated` | A graph is rendered in 2D/3D or gameplay | projection_id, algorithm, parameters_hash, source_state_hash, hidden_facts, residual | The rendered view is distinguishable from primitive facts |
| `admin.command.applied` | An authorized in-simulation command changes state | actor, command, target, branch_id, prior_hash, resulting_hash, rule_version | A live edit is explicit and replayable |
| `timeline.branch.created` | An edit or rewind creates a divergent history | parent_branch, branch_id, causal_parent, state_hash, reason | History was branched rather than silently overwritten |
| `gui.rule_selection.applied` | A checked catalog selection is applied to the editor | selected_rule_ids, ordered_rule_hash, run_id_or_null | The exact enabled rule set is visible and saved |
| `gui.playback.rate_changed` | A valid signed rate is accepted | old_rate, new_rate, unit, cursor, run_id | The rate control has an explicit interpretation |
| `gui.playback.cursor_moved` | Playback advances or reverses recorded rewrites | from_cursor, to_cursor, direction, state_hash, run_id | Display state follows event history in order |
| `gui.playback.paused` | The user pauses playback or sets rate to zero | cursor, direction, run_id, reason | Playback stops without losing its cursor |
| `gui.run.progress` | A forward chunk completes | first_event_id, last_event_id, rewrite_count, elapsed_ms, events_per_second, graph_hash | Chunking did not skip or reorder individual rewrites |

### Bad events

| Event | When | Required fields | Means |
|---|---|---|---|
| `rulepack.generation.failed` | The sampler cannot produce a legal pack under the declared constraints | catalog_version, pack_seed, constraints, reason | Candidate generation or catalog constraints are inconsistent |
| `rewrite.no_eligible_target` | A selected rule has no legal target | run_id, rule_id, match, selector, eligible_count | The rule cannot act as described and did not invent a connection |
| `experiment.nonreproducible` | Same pinned inputs yield materially different claimed results | input_hash, runs, metric_spread, threshold | Determinism or statistical repeatability failed |
| `claim.reference_mismatch` | A claimed result misses its declared reference bound | claim_id, metric, error, allowed_error | The claim is not supported at the stated accuracy |
| `geometry.calibration.failed` | The controls are not distinguished within declared limits | estimates, reference_dimensions, errors, thresholds, seed_spread | Do not use this estimator to claim candidate geometry |
| `projection.fact_mutation` | Rendering or embedding changes primitive relations | source_hash_before, source_hash_after, projection_id | A view incorrectly changed the model |
| `stage.skipped` | A later layer is claimed without its prerequisite gate | claimed_stage, missing_gates, claim_id | The inference chain is unsupported |
| `experiment.budget_exceeded` | A declared resource bound is exceeded | budget_name, limit, observed, phase | The experiment cannot meet its declared execution budget |
| `gui.playback.reverse_underflow` | Reverse playback requests a state before the initial graph | cursor, requested_steps, run_id | The cursor was incorrectly moved before event zero |
| `gui.playback.state_mismatch` | Applying an event delta does not match the recorded state hash | event_id, expected_hash, observed_hash, cursor, run_id | Rewind/replay corrupted or misapplied graph history |
| `gui.run.limit_invalid` | An event limit is outside the declared range | requested_limit, minimum, maximum | The GUI silently accepted or changed an invalid event limit |
| `admin.command.rejected` | Unauthorized, ambiguous, or stale-target command is refused | actor, command, target, reason, active_branch | The control authority correctly prevented an invalid edit |

### Accuracy indicators

Each research phase must predeclare numeric thresholds appropriate to its
observable, reference data, and scale before candidate results are inspected.
Record error and uncertainty, scale range, sample count, cross-seed and
cross-scheduler variance, held-out prediction accuracy, and resource use.
Thresholds are not universal constants. Unknown thresholds keep the phase in
`DRAFT`; they must not be invented after seeing a favorable result.

For randomized graph sweeps, report dimension as scale-window estimates with
uncertainty; motif-family recurrence as present runs / eligible runs; observed
persistence in event checkpoints; graph-profile vectors; and causal descendant
count/depth/hop radius for propagation-like cascades. Do not collapse these into
one “complexity” or “stability” score until the user approves an operational
definition and predeclares thresholds. A graph growing to its resource cap is a
budget-limited result, not evidence of a stable structure.

For live control, report command acceptance/rejection counts, stale-target
rate, branch/replay hash agreement, and the ratio of simulated events advanced
to wall-clock time. Fast-forward must preserve the same causal event sequence
and final state hash as ordinary playback of the same requested range; only
rendered frames may be skipped. A failed command must not change simulation
state.

For the graph toy GUI, record the exact rewrite cursor and signed rate multiplier.
At `1.0`, preserve the current automatic cadence (one rewrite every 400 ms);
positive fractional rates use accumulated credit so no event is dropped, and
rates above `1.0` process multiple separately ordered rewrites per playback
interval. Long bursts are split into bounded UI chunks; every rewrite remains
separate in the append-only run journal, while rendering and the visible feed may
be coalesced. Rate `0` pauses. Any finite nonzero signed multiplier is accepted;
its magnitude is a requested rate, not guaranteed machine throughput. The
interactive rewrite limit is 1–999,999. No-match and graph-cap stops remain
separate from the rewrite limit.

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

### The 25 proof gates

Every gate has a required proof artifact and names the next gate it unlocks.
The reviewer records `passed`, `failed`, or `blocked`; there is no silent skip.
The chain is a practical ordering, not a claim that nature itself has these
clean boundaries. Some gates will need many subprojects and reference suites.

| # | Gate / objective | Proof required to mark done | Unlocks |
|---:|---|---|---|
| 1 | **Define primitive relations.** Specify whether the first substrate is a simple graph, multigraph, or hypergraph; for v1 use opaque node IDs and adjacency only. | Schema, invariants, and validation show no coordinates, dimensions, clocks, physical labels, or meaning encoded in node IDs. | 2 |
| 2 | **Define an explicit local rule language.** Rules are experiment inputs, not hidden node properties. | Versioned rule grammar, matching semantics, symmetry policy, and invalid-rule examples; same manifest parses identically. | 3 |
| 3 | **Apply one local rewrite.** A rule changes only a matched local relation pattern. | Before/after state hashes and consumed/produced relation sets prove the change is atomic and local. | 4 |
| 4 | **Build causal event history.** Events link to earlier events whose outputs they consume. | Event-DAG validation proves every parent exists earlier in causal history; unrelated events remain unordered. | 5 |
| 5 | **Replay and compare schedules.** Same pinned event choices reproduce the same state; alternative schedules are compared where allowed. | Replay hashes match exactly for identical histories; declared disjoint rewrites commute or the counterexample is retained. | 6 |
| 6 | **Make an inspectable experiment record.** Human and AI can see what changed and why. | Bounded JSONL event stream, summary, manifest, and artifact links pass schema and referential-integrity review. | 7 |
| 7 | **Run human/AI experiment batches.** Compare rule variants and seeds without editing results. | A batch reproduces from its manifest; failed, null, and successful runs all appear in a comparison report. | 8 |
| 8 | **Name patterns without drawing them.** Detect repeated subgraphs from relational structure. | Canonical pattern identities agree across node relabelings; known positive and negative controls separate. | 9 |
| 9 | **Measure persistence and reproduction.** Test whether patterns last, recur, combine, or create new patterns. | Survival/recurrence distributions across seeds and disturbances beat declared controls; variability is reported. | 10 |
| 10 | **Calibrate geometry instruments.** Give a hidden-coordinate evaluator known 2D and 3D control graphs while the estimator sees only adjacency. | Predeclared dimension/reconstruction errors and uncertainty meet thresholds across graph sizes, relabelings, and control seeds. | 11 |
| 11 | **Recover an intrinsic distance.** Infer relational distance without storing positions in the candidate state. | Independent distance observables agree within declared error on blinded controls; non-unique embeddings are reported. | 12 |
| 12 | **Find a stable 3D-like phase.** Apply calibrated instruments to graphs generated by the candidate rules. | Multiple dimension/geometry observables show a scale-stable 3D regime across seeds and schedulers, predict held-out graph relations, and avoid hub/pathology controls. | 13 |
| 13 | **Recover spacetime-like behavior.** Combine event causality and intrinsic geometry. | Blinded causal/geometry references are recovered within predeclared bounds; no global physical clock is smuggled in by scheduler order. | 14 |
| 14 | **Define field observables.** Derive coarse quantities from relations/events instead of inserting “field” labels into primitive nodes. | A field candidate has an exact estimator, units/normalization convention, resolution mapping, and competing null models. | 15 |
| 15 | **Recover field-like laws.** Test whether local changes propagate as stable large-scale fields or waves. | Resolution refinement, symmetry/locality, stability, and held-out prediction errors meet predeclared field-model bounds. | 16 |
| 16 | **Find localized excitations.** Identify persistent patterns that move through the relational background. | Blind tracking shows identity, localization, and propagation under background rewrites, distinct from random-walk and static controls. | 17 |
| 17 | **Measure interactions and conserved quantities.** Test scattering, binding, and transfer between excitations. | Repeated interaction outcomes and candidate invariants match predictions within error; counterexamples and violations are reported. | 18 |
| 18 | **Recover particle families, including quark-like composites.** Compare excitation families to a declared particle model. | Held-out spectra, charges, composite behavior, and interaction outcomes pass a named reference suite; fitted inputs are distinguished from predictions. | 19 |
| 19 | **Recover electrons, nuclei, and stable atoms.** Build atomic structure from validated lower-level behavior. | Independent stability, transition, and spectrum measurements pass declared bounds without renderer-assigned species labels. | 20 |
| 20 | **Recover elements and chemistry.** Identify element types by validated atomic properties and form molecules. | Held-out element spectra/abundances and molecular structures, bonds, reactions, and energy changes meet declared reference bounds. | 21 |
| 21 | **Recover gravity-like structure and stars.** Explain aggregation, stellar behavior, and element production using earlier layers. | Multi-scale predictions match independent astronomical/validated simulation references, including conservation and approximation errors. | 22 |
| 22 | **Recover planetary environments and prebiotic chemistry.** Establish the conditions under which complex chemistry persists. | Held-out environment and reaction-network predictions pass stated bounds; no organisms or outcome labels are scripted into the substrate. | 23 |
| 23 | **Recover cells and evolving life.** Support self-maintenance, replication, heredity, variation, and selection. | Independent tests demonstrate all declared life/evolution criteria and novel adaptation against abiotic and hand-coded controls. | 24 |
| 24 | **Recover intelligence, humans, culture, and experience.** Support nervous systems, learning, social accumulation, language, and human-like behavior; investigate feeling/experience separately. | Held-out learning, behavior, communication, and cultural predictions pass. Subjective experience remains blocked unless an agreed operational criterion can be tested; behavior alone is insufficient. | 25 for measurable intelligence/culture; subjective-experience claim stays blocked |
| 25 | **Reach the editable universe mirror.** Evolving inhabitants build tools/computers and AI; user can inspect, branch, fast-forward, replay, and issue privileged in-simulation commands. | In-model computation is demonstrated from the validated lower layers; un-scripted developmental history yields computers/AI; console edits create auditable causal events; long-range replay/prediction matches a declared 1:1 reference scope. Exact universal equivalence and subjective identity remain unproven unless separately operationalized. | End goal; future sub-gates required for broader scopes |

### First concrete start

The first visible experiment is a **measurement calibration**, not a search
for a universe rule. Use the existing graph-only toy as scaffolding:

1. A fixture generator makes periodic square-grid and cubic-grid control
   graphs. Coordinates are used only to make known controls, then discarded;
   the measuring function receives only adjacency.
2. Scramble opaque node IDs across independent seeds so labels cannot reveal
   the answer.
3. From sample nodes, count how many nodes are reachable within 1, 2, ...
   connection hops. Fit the slope of `log(reached nodes)` against
   `log(connection hops)` over the declared scale window. This is an estimated
   ball-growth dimension, not a physical distance measurement.
4. Report the estimate, spread across seeds/samples, known control dimension,
   graph size, and connection count in the GUI, `events.jsonl`, and
   `summary.json`.
5. V1 controls use side length 20, seeds 0-4, eight sampled origins per seed,
   and fit radii 2-6. Before looking at results, require each mean estimate to
   be within 0.8 of the known dimension, the 3D-vs-2D estimate gap to be at
   least 0.5, and the between-seed standard deviation to be at most 0.35 for
   each control. Record these as calibration thresholds, not universal
   scientific constants.
6. Calibration passes only if all three checks pass. If it fails, retain the
   result; any estimator change gets a new method version and thresholds are
   declared before its next run. Do not tune against candidate-rule results.
7. Only after controls pass, measure rule-generated graphs (Gates 11-12).

This proves the instrument works on controls. It does not prove that the
candidate rules generated physical 3D space. A WASD/jump scene may be built as
a separate visualization/gameplay projection; it is not a substitute for
Gates 10-13.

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

### Live editing, admin commands, and fast-forward

- Every admin action targets a named simulation instance and version. A
  command such as `fly` changes only an in-simulation observer/player capability.
- State-changing commands append a causal event with authenticated actor,
  command, target, prior and resulting state hashes, rule version, and branch
  ID. They never rewrite the past invisibly.
- Fast-forward processes the same declared event rules and records skipped
  display frames separately. It may not skip or alter causal simulation events.
- Rewind, replay, and branch operations retain the source history and establish
  a new branch when edits diverge. The user can compare branches and return to
  the prior state.
- A human may intervene at any simulated scale only through explicit console
  authority. Model inhabitants do not receive those privileges unless the
  simulated rules make them available.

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
memory, output size, and concurrent runs. Interactive GUI playback accepts up
to 999,999 rewrites and any finite signed speed multiplier; graph caps remain
separate stop conditions. These are requested limits, not a promise of runtime
or throughput on any machine. Report machine details, software revision, run
seeds, achieved events per second, UI chunk duration, resource peaks, experiment
duration, and JSONL paths. A bounded visible event-feed window may omit old rows
from the GUI, but the append-only journal and reversible playback deltas must
cover every generated rewrite. Research accuracy is not traded for throughput
without a recorded change to the experiment contract.

## Acceptance

This specification is a research direction, not a claim that any stage beyond
the current toy has passed. A phase is accepted only when:

1. Its hypotheses, alternative explanation, controls, observables, reference,
   thresholds, sample size, and stopping limits were recorded before inspecting
   candidate results.
2. All required good events exist with correct fields; no unexplained bad event
   exists; numerical indicators meet the predeclared bounds.
3. For the randomized rule-pack v1 slice, the manifest pins catalog version,
   pack seed, per-run seeds, scheduler, bootstrap mode, budgets, and source
   revision; every generated pack has a run or an explicit rejection record.
5. The result reproduces from pinned inputs and survives an independent attempt
   to find a counterexample or confounder.
4. A human accepts the claim wording and records the boundary of what it proves.
6. The next stage is opened only after its prerequisite gates pass or a human
   explicitly records a scoped exception as a separate hypothesis.
7. Every numbered gate has a proof bundle, a recorded reviewer decision, and
   exactly the declared unlock edge; a failed or blocked gate cannot be
   bypassed by renumbering later stages.
8. In the mirror-control phase, authorized commands append replayable events,
   unauthorized/stale commands are rejected without state changes, and
   fast-forward matches normal replay for the same causal event range.

## History: attempts and related evidence

- The graph-only Python toy v1 and its bounded motif batch are recorded in
  [the graph-only experiment issue](../../issues/architecture/20261127-build-graph-only-nodes-and-connections-experimen-issue-f4010cef4fc0.md)
  and [its changelog](../../changelog/2026-11-27/20261127_2257-graph-only-nodes-toy-v1-gui.md).
- The user's universe-mirror research request is preserved verbatim in
  [its capability issue](../../issues/capability/20261130-specify-staged-relational-universe-emergence-res-issue-45bf4defd860.md).
- The user's proof-ladder and live-editing request is preserved verbatim in
  [the 25-gate capability issue](../../issues/capability/20261201-specify-25-proof-gates-to-a-live-editable-univer-issue-fa73a49c9115.md).
- The request for a visible Python control experiment is preserved verbatim in
  [its capability issue](../../issues/capability/20261201-show-graph-only-2d-versus-3d-geometry-calibratio-issue-175bbdf65d06.md).
- Selectable rule cards and signed-speed event playback are tracked in
  [their capability issue](../../issues/capability/20261201-selectable-rules-and-signed-speed-graph-event-pl-issue-de0206b583ff.md).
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
3. What should v1 assume before any rule can fire: one isolated seed node, or
   an empty graph with an explicit one-time genesis event?
4. Which target selectors count as local: matched nodes, a bounded hop radius,
   or any eligible node in the graph? Should global selectors be disallowed in
   the first rule-search phase?
5. Should rule choice be priority, seeded random, round robin, or a comparison
   across schedulers? How should incomparable edge-creation events be ordered
   for oldest/newest selectors?
6. Should the authoring format be JSONC with comments, while runs store an
   immutable normalized JSON snapshot and hash? Which history should be kept
   for edited files and AI-generated variants?
7. Which first stability measures and numeric thresholds should Gate 1 use for
   recurrence, persistence, composition, and bounded graph growth?
8. What are the first controls, reference datasets, numeric thresholds, and
   run budgets for geometry recovery?
9. How should an effective field be defined so that it is discovered from
   measured relational observables rather than inserted as a node label?
10. Which particle-physics, chemistry, astronomy, and life reference suites are
    authoritative at each later gate?
11. What does “1:1” mean at each scale: exact microstate identity, observational
    equivalence, or prediction/replay within bounds? No finite test can establish
    unbounded universal identity without an agreed operational definition.
12. What additional definition would be needed before making any claim about
    subjective identity or consciousness? This spec makes no such claim.
13. Which privileged commands exist, who is authorized to use them, and what
    scope/history controls prevent accidental edits to a different universe or
    branch?
14. How should the user define “fast-forward”: more simulated events per wall
    second, skipping rendering, or both? These must be reported separately.
15. What first sweep size should be the default: pack count, rules per pack,
    seeds per pack, event horizon, and node/connection caps?
16. Should randomized packs be uniform over rule cards, balanced by rule family,
    or weighted by user/AI proposal? How should invalid/no-match packs count?
17. Which graph-profile and motif-family definitions are enough to call a
    structure “complex,” and what null controls should be used?
18. What controlled perturbation should test propagation after the initial
    causal-cascade measurement, and what result would distinguish a persistent
    signal from an ordinary branching rewrite chain?
19. Should the initial pack size (8 packs x 4 seeds x 2 bootstrap modes) stay
    the GUI default after the first runtime measurements, or should it grow?
20. Should dimension fit validity require additional scale-fit diagnostics before
    any candidate estimate is shown as a numeric value?
21. Should reverse playback remain an ephemeral view cursor, preserving the
    recorded future, or should changing rule selection while rewound create a
    new history branch? The initial GUI behavior preserves the future and only
    resumes generation at the recorded tip.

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

Each row groups independently reviewable implementation work; the 25 gates
above define the proof/unlock order inside each phase.

1. **Research instrument (Gates 1-10):** settle the relation/rule schema,
   replay, journal, and hidden-geometry controls. No physical emergence claim.
2. **Geometry (Gates 11-13):** test intrinsic distance, stable dimension, and
   causal spacetime behavior. Build the WASD scene only as a separate
   projection, with explicit game-scale conventions.
3. **Fields and matter (Gates 14-20):** independently define and validate
   field observables, excitations, interactions, particle models, atoms,
   elements, and chemistry.
4. **Cosmos and life (Gates 21-23):** test gravity-like behavior, stars,
   planetary/prebiotic environments, cells, and evolution with reference data.
5. **Intelligence and editable mirror (Gates 24-25):** validate learning,
   social/cultural emergence, in-model computing/AI, console authority,
   fast-forward, replay, and bounded mirror predictions. Conscious experience
   and exact universal 1:1 remain blocked until their definitions are agreed.

### 2026-12-01 — Add randomized combinable rules and measurements

Decision: Add a broader catalog of local graph rewrite cards and authorize a
bounded v1 experiment that samples combinations, repeats each pack across
seeds, and measures topology, dimension candidates, motif families, persistence,
composition, graph growth, and causal propagation-like cascades. Preserve null
and failed runs. Treat JSONC comments, rule selection, match selection, graph
start assumptions, and all metrics as pinned experiment inputs. No result from
this sweep is accepted as physical space, a field, or a law of nature.

Rationale: The user wants many rules that can be combined at random and wants
to observe whether stable/complex structures or propagation emerge. Separating
pack-selection randomness from within-run scheduling makes results repeatable
and interpretable. Event and graph-hop measurements do not imply physical time
or distance.

Evidence/context: User request in linked context `ctx-15cdc4499e5d`; issue
`issue-175bbdf65d06`.

Agreed by: User requested the randomized rule experiment. This authorizes the
bounded Python toy work described here; later research gates remain unapproved.

### 2026-12-01 — Record modular rule-language brainstorm as proposals

Decision: Capture the user's request for easy-to-edit, commentable rule files,
copyable rule examples, combinations, and a visible history of attempted runs.
Record candidate conditions, actions, target selectors, seed/genesis choices,
scheduling, and repeatability measures as proposals only. The existing JSON
list remains the only supported rule format; no future schema is authorized by
this entry.

Rationale: The user is unsure how rules choose a target and how a graph can
begin from nothing. The proposal distinguishes explicit assumptions from
emergent outcomes and keeps future AI-authored rules auditable and replayable.

Evidence/context: User message in linked context `ctx-9fd676087aea`;
issue `issue-175bbdf65d06`.

Agreed by: User requested brainstorming and spec content. The rule schema
remains open; this entry authorizes only the bounded randomized graph-rule
sweep and measurements described in this spec.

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

### 2026-11-30 — Add a proof-gated route to the live-editable mirror

Decision: Expand the desired end state to a 1:1 universe model with in-model
computing, evolving humans and AI, live simulation edits, fast-forward, branch,
and replay controls. Order the path as 25 proof gates, each unlocking the next
only with a reviewable proof bundle. Treat unlimited time and money as an
engineering planning assumption, not as evidence. Keep commands inside the
simulation. Leave exact 1:1 equivalence and subjective experience unresolved
until they have agreed operational standards.

Rationale: The user wants an ambitious magic-wand target but also wants each
step to be demonstrated before building on it. Explicit proof gates preserve
the end goal without turning speculation into a claimed result.

Evidence/context: User report and linked context `ctx-a3aad9f0eeff` in issue
`issue-fa73a49c9115`.

Agreed by: User requested the end goal and proof-gated sequencing; this draft
records it for review and authorizes no implementation.

### 2026-11-30 — Explain local rules and specify a visible control experiment

Decision: Add a plain-language local rewrite example and clarify that rule
quality has separate levels: correct execution, repeatable patterns, measured
geometry, and physical prediction. Specify a GUI experiment that estimates
ball-growth dimension from adjacency-only, ID-scrambled 2D and 3D controls
before measuring rule-generated candidates.

Rationale: The user is unsure how local rules are written and asks for an
experiment they can see in the existing Python tool. Known controls can teach
how a local rule and graph measurement work without pretending a control graph
shows that physical space emerged.

Evidence/context: User report and linked context `ctx-96cb29f6e821` in issue
`issue-175bbdf65d06`.

Agreed by: User requested a visible Python experiment; this spec entry defines
its target behavior and authorizes implementation of this bounded calibration.

### 2026-12-01 — Add selectable rules and signed event playback

Decision: Add a checkbox per graph-rule card, persist the user's active rule
selection and playback rate in presets, accept a 1–999,999 interactive rewrite
limit, and interpret signed playback speed as forward or reverse traversal of
recorded rewrite events. Negative playback inverses graph deltas; it never
removes or reorders the append-only journal. `1.0` remains one rewrite per the
existing 400 ms cadence, zero pauses, fractional rates accumulate credit, and
higher rates process ordered chunks.

Rationale: The user wants to choose combinations directly in the GUI, run at
multiple speeds, and treat negative speed as moving backward through event
order. A reversible display cursor makes this explicit while preserving the
causal event record and deterministic future.

Evidence/context: User request and context `ctx-bc1c07805f8b`, tracked in issue
`issue-de0206b583ff`.

Agreed by: User clarified that negative speed means play backward.

### 2026-12-01 — Add randomized local rule-pack exploration

Decision: Implement 16 graph-only rule cards and a reproducible sweep that
combines 2–4 distinct cards, repeats each pack across four seeds and two
bootstrap modes, records per-run events, and measures graph motifs, components,
cycle rank, exploratory hop-growth dimension, motif recurrence/lifetime, and
causal rewrite depth. Keep all results explicitly non-physical.

Rationale: The user wants to combine general rules and compare what persists,
propagates, or builds complex structures. Fixed seeds and saved manifests make
interesting runs repeatable and AI-readable.

Evidence/context: User request and context `ctx-15cdc4499e5d` in issue
`issue-175bbdf65d06`. Sweep seed 42 completed 8 packs × 4 seeds × 2 bootstrap
modes (64 runs, 100 rewrites/run): open paths appeared in 32/64 runs, triangles
in 16/64, squares in 9/64; 31 runs became quiescent and 33 reached the rewrite
limit. Dimension fits were exploratory-only; graphs frequently had many
components. Artifacts are in `.dev/emergence-toy/runs/rule-sweep-2026-12-01T01-34-50.219783Z/`.

Agreed by: User asked for the rule combinations and measurements; this entry
records the bounded v1 design and its first observed result.
