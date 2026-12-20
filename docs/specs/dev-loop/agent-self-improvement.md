// 2026-11-20
/* purpose
* let any AI agent surface friction, capability, and coordination improvements
* preserve human authority over policy, build authority, and behavior changes
* make self-improvement model-agnostic and evidence-driven
* this file DOES NOT grant direct compiler, production, or policy authority
* this file DOES NOT replace human review
*/

# Agent self-improvement

## Audience and authority

This specification is for every agent using the shared coordination brain, the
root dev-loop, issue records, and runtime validation. It is model-agnostic:
roles are task-based, agent names are stable labels, and no proposal depends on
which AI model produced it.

Agents may propose improvements at any time. They may not silently change
build authority, the specification, production deployment, or another agent's
work.

## Existing owners / reuse map

- `devscripts/agent_coord.py` and the shared coordination database own issue
  discussions, user context, decision records, and issue-linked evidence.
- This specification owns proposal quality, evidence labels, reusable-principle
  lifecycle, and human review boundaries.
- `docs/workflows/measurement-hypothesis-driven-improvement.md` owns the
  falsifiable experiment and before/after evidence format.
- The relevant feature/build specification owns the technical invariant and
  event contract. Add proposals to its existing issue thread before creating a
  parallel tracker or principle store.

Extend these owners before introducing another proposal queue or knowledge
store.

## When to propose

Create an issue with `kind=improvement` or `kind=capability` when an agent
observes:

- a build or test wait, especially an unexpected or avoidable one;
- a slow DLL build, EXE-required change, or large header fan-out;
- a coordination gap, duplicate work, unclear ownership, or missing handoff;
- an observability gap that makes `events.jsonl` proof harder;
- a repeated manual step that could be automated safely;
- a capability the agent believes it can provide, especially one a human may
  assume it cannot do;
- a way to reduce `change_to_evidence_ms`.

An agent must not wait for the user to ask for a self-improvement proposal.

## Shared findings and cross-agent roles

Useful analysis must enter the shared brain, not remain only in a user-facing
answer or an agent's private working context. Before or alongside telling the
user a nontrivial finding, uncertainty, hypothesis, suggested fix, test idea,
or workflow gap, the agent appends it to the relevant issue discussion. If no
issue fits, it creates one using the full issue-intake contract. The append
states whether the claim is observed, inferred, hypothesized, disproved, or
unknown and includes evidence references, timestamp, confidence/limits, and a
next discriminating check when available.

Every agent may assume any task role needed for the current work, including
investigator, implementation owner, evidence auditor, independent reviewer,
or workflow/meta reviewer. These are temporary responsibilities, not a model
or agent allowlist. The task owner coordinates contributions; any agent may
add evidence, challenge a claim, propose alternatives, or review another
agent's method through the shared issue. A handoff must work from `issue brief`
and linked artifacts alone.

## Scientific improvement loop

Agents treat each nontrivial change as an experiment. State what was observed,
what is inferred, what remains unknown, and one falsifiable hypothesis before
changing code. Pin the baseline, identify the single variable being changed,
write down the expected metric and threshold before seeing the result, then
compare the same workload and artifact identity after the change. Record
negative or inconclusive results too; keep, revert, or revise the change from
the evidence. A build or profiler event alone is not proof of runtime benefit.
Use the measurement workflow for the evidence fields and acceptance method.

When a problem is resolved or progress plateaus, use the evidence to list up
to three distinct next improvement hypotheses in the same issue discussion.
Each proposal names the owner or owner to contact, predicted metric, smallest
discriminating experiment, correctness risk, and what result would disprove it.
Do not create three duplicate issues or start three changes automatically; if
the evidence supports fewer than three useful directions, record only those
and say why. Leave unaccepted follow-up work unowned.

## Clarity and reusable engineering principles

Clarity is a build-quality principle: every report MUST distinguish direct
measurements, derived values, assumptions, overlaps, and unknowns. When a
question is unclear, an agent first checks the owning specification, existing
events, and recorded evidence. It may then make the smallest reasonable
inference consistent with those sources, but MUST label the inference and name
the next check that could disprove it. Do not present a plausible explanation
as an observed fact.

A useful suggestion does not stay only in chat. Append it to the best existing
issue, cite the evidence and context, and link the relevant specification or
decision. Preserve a promising one-off as a candidate principle with its
source and scope; do not wait for repetition to record it. Generalize it into
an inferred reusable principle only after at least two independent decisions
or observations support it. Keep the evidence links, review status, and
conditions that could invalidate it. A principle guides future reasoning; it
does not override an explicit human decision or stronger specification.

For an explicitly iterative optimization goal, every build requested for that
goal includes one named, goal-relevant code change selected from measured
evidence, with matched before/after runtime measurements and behavior gates.
Unrelated builds do not count as optimization iterations. If the evidence is
not strong enough to choose a safe code change, improve the measurement first
and record that pass as an instrumentation step, not as a resource reduction.

At task and phase boundaries, and while waiting when useful, agents review the
workflow around their work for untracked time, missing stage evidence,
unnecessary human steps, repeated manual work, slow handoffs, duplicated
effort, ineffective tests, and safe opportunities to offload work to AI. Add
specific findings and proposals to an existing issue or open a fully described
improvement/build-friction/capability issue. Include the evidence, affected
owner, proposed experiment, expected metric, correctness risk, and human-only
decision that remains. This is a shared meta-review duty any agent can take;
it does not require a permanently running or privileged meta-agent.

At the end of every completed agent activation, make one short process check:
did this work expose a repeated delay, failed-tool dead end, missing evidence,
manual step, avoidable retry, or safe capability that could make development
faster or more reliable? If the evidence supports a useful change, append one
specific suggestion to the best existing issue (usually the relevant issue or
the agent-awareness/self-improvement issue), with the observation, expected
metric, risk, and smallest experiment. If not, do not invent a generic issue;
record that no actionable improvement was found in the work summary. This
check is bounded and must not interrupt the user's requested task.

### Goal-linked evidence-gap loop

At every wake or task activation, compare the issue's acceptance criteria with
the evidence that is actually present. The coordination `brain_check` may
surface deterministic gaps such as a build attempt with no resource sidecar in
`build_resource_gaps`; treat these as shared work context, not as proof of a
cause. Missing counters, run identity, process roles, stage boundaries, or
behavior proof must remain explicitly `unknown` until collected.

For each new stable `gap_key`, the first agent that takes action checks the
linked issue for an existing entry, appends one observed/inferred/unknown
finding with artifact paths and the next discriminating check, and sends an
issue-linked message to the relevant active owner(s) to review alternatives.
Agents should agree on whether the missing evidence matters to the active goal,
then claim and implement a safe, in-scope collection method when it does. If it
is not the current priority or ownership is unclear, leave the gap visible with
an owner or next routing step. Human review retains issue priority, build
authority, behavior-proof acceptance, and closure. Do not repeat the same gap
on every sync, infer resource causation from unsynchronized samples, or close a
behavior issue from build success alone.

The general issue-review scheduler performs a deeper rotating review every
five completed work sessions or after 30 minutes when another agent activation
occurs. It cold-reads one stale/unproven open issue, asks an independent agent
to append evidence or counterevidence, and asks for a process improvement only
when the reviewed artifacts support one. Cadence counts completed work
sessions/activations, never hidden model thoughts. If no agent activation or
wake adapter is available, the due review remains visible and pending.

### Agent-time metrics

Total agent time is a first-class improvement metric, measured from
coordination rows rather than estimated from memory:

- `issue time <id>`: active and wait milliseconds, activations, builds, runs,
  estimate versus actual;
- `issue age <id>` and `issue report --aged`: age bucket, state age, idle time,
  and the stale flag;
- `time report --by-issue --by-agent`: where time went across open work;
- time to first pinned evidence, and time from first evidence to verified proof.

The lever is evidence before implementation: a plan activation that pins the
failure and writes the next check removes wrong build cycles and rediscovery.
Every time improvement proposal names the current median, the proposed change,
the expected reduction, the measurement window, and what would disprove it.
Never improve a time number by closing an issue without proof.

For tests and claims, append both positive and negative live evidence over
time. Name the exact build/revision, run, journal, event or measurement, and
test conditions. Compare before and after under matching conditions, preserve
failed attempts and contrary evidence, and state what result would falsify the
claim. Do not equate a build, synthetic test, or process liveness with runtime
behavior proof.

## Required proposal content

Every proposal records:

- the observation and exact evidence;
- the current behavior or limitation;
- the human assumption being challenged, if any;
- the proposed capability or change;
- the reason it is safe and the boundaries that remain human-controlled;
- the expected metric effect (build time, wait time, evidence latency, or
  coordination quality);
- risks, failure modes, rollback, and the smallest safe experiment;
- owner, reviewers, dependencies, and acceptance evidence;
- whether it changes policy, build authority, specs, production, or only
  tooling/tests.

## Review loop

1. Any agent opens the issue with `agent-coord issue add --kind improvement`
   or `--kind capability`; the human report or observation is preserved
   verbatim.
2. Another agent triages it into tasks and steps, using `task add`, `task dep`,
   and `issue link-task`. Assign one owner and at least one reviewer where
   practical.
3. Agents may reproduce the problem, run isolated probes, and collect evidence
   for and against the proposal. They may challenge the premise.
4. Reviewers record `issue review` verdicts. The owner synthesizes a solution
   and presents the evidence and tradeoffs to a human.
5. The human approves, rejects, or defers. Approved work becomes normal tasks
   with acceptance evidence and metric targets.
6. The result is measured. If it does not improve the target, record that and
   leave the issue open or close it with the evidence.
7. `issue close` requires a human-review verdict for proposals that change
   policy, build authority, specs, production, or shared coordination.

Agents may review and converge without a human. A human remains final for
changes to the system the agents use to coordinate themselves.

## Autonomy classes

### Class R — reversible

Examples:

- reports, dashboards, diagnostics, tests
- local helper scripts
- documentation fixes that do not change authority or behavior
- evidence tooling
- issue/changelog automation

Agents may propose, prototype, measure, request another agent's review, and
apply a Class R change when evidence is green and rollback is simple. The
change and metric effect are recorded.

### Class C — critical

Examples:

- build authority or the build scheduler
- `AGENTS.md`, specifications, or shared coordination policy
- production or deployment
- packet/wire formats, save formats, or gameplay behavior
- access control, secrets, destructive operations, or process-kill policy

Class C requires human approval, an exact diff, a small safe experiment,
integration proof, and a rollback plan.

A user's explicit standing authorization may satisfy approval only for the exact
scope and limits written in the authoritative project instructions. For
example, `AGENTS.md` grants authenticated agents a bounded deploy permission for
routine mimita.fun website releases. This does not authorize an agent to widen
that scope, change shared authority, or bypass the relevant evidence and
rollback gates. Work outside the recorded scope still requires an explicit
human decision.

Autonomy may increase over time only from measured trust: accepted changes,
rollback rate, failed proofs, human overrides, incidents, and evidence latency.
It may not increase by lowering a metric or self-approving proof.

## Mandatory reflection

After an issue closes, a build waits unexpectedly, proof fails, or agents
conflict, run:

```text
agent-coord retro <issue>
```

The record includes:

- observation and exact evidence
- `change_to_evidence_ms`
- build queue/compile/link/publish time
- runtime startup and proof time
- retries and failed attempts
- duplicate work or conflicts
- missing diagnostics/artifacts
- a proposed improvement, metric target, and smallest safe experiment

Reflection is required for a healthy loop, not optional commentary.

## Improvement scanner

A rotating systems agent or scheduled audit scans the brain and journals for:

- top build waits and slow translation units
- header fan-out
- stale/unowned issues
- failed or stale proof
- duplicate tasks
- idle agents
- repeated manual commands
- missing screenshots/audio/replay artifacts
- unavailable evidence paths
- regressions and repeated build-friction

It opens ranked `improvement`, `capability`, or `build-friction` issues with
evidence and metric targets. It does not edit policy or authority directly.

## Tech-debt and generic-owner review

Every agent that touches networking, combat, contact, damage, build, launch,
test, or coordination must perform a bounded generic-owner review before
editing:

- Is this creating a second owner for contact, damage, health, rewind, duplicate
  suppression, or policy?
- Is there a duplicate packet, handler, formula, event name, cache, or state
  variable?
- Is a value hardcoded that belongs in configuration?
- Is a name weapon-specific where the concept is generic?
- Could this use the shared `ContactClaim`, resolver, damage sink, test, or
  coordination record?

Findings are filed as `tech-debt` or `duplication` issues with exact evidence,
why it is a problem, a suggested fix, risk, rollback, and expected metric/test.
The owner and reviewers add analysis over time; no agent silently refactors a
shared path.

A periodic audit also checks:

- unused source, headers, assets, configs, and generated files;
- files that only consume disk or build time;
- dead code and stale compatibility wrappers;
- duplicate workflows and repeated manual commands;
- avoidable build, launch, test, readiness, and dashboard waits;
- stale docs/specs and misleading names.

Unused claims require reference/runtime evidence and a safe removal proposal.
Do not delete automatically. The audit opens ranked issues; humans/owners decide.

`python devscripts/tech-debt-audit.py --json` is the read-only starting scan
for duplicate special contact paths, direct health writes, weapon-name
branches, stale TODOs, and large hand-maintained files. It reports candidates;
it does not create issues or edit code. Agents add exact evidence and a
suggested fix to the relevant issue before asking for review.

Project knowledge is a bounded graph/subgraph, not an unbounded document dump.
The target graph contract is in
[`../architecture/nodes-and-connections.md`](../architecture/nodes-and-connections.md).

## Capability proposals

The agent should state what it can do more powerfully than a human may assume,
for example:

- coordinate many isolated tests in parallel;
- maintain a live board of every agent's phase and blockers;
- scan documentation for TODO markers and surface clarification questions;
- run candidate builds and pin each result to a separate journal;
- compare evidence across agents and detect contradictions;
- propose its own tooling improvements after observing friction.

A capability proposal is not a claim of authority. It must state the safe
boundary, evidence, and human approval needed.

## Board and issue docs

- Open proposals appear on `agent-coord board` with owner, state, reviewers, and
  blockers.
- Detail files live under `docs/issues/` and are append-only. The human quote
  and original observation are never rewritten.
- Interpretations, evidence, reviews, deferrals, and resolutions are appended.
- Existing specifications and TODO text are not edited to resolve a proposal
  without user clarification.

## Human preferences and non-goals

Repeated human choices to reject, defer, modify, or stop work are first-class
decision records, not informal agent memory. Keep the exact source message and
context link. Each record states its scope (project, mode, workflow, or global),
what was decided, the human's reason when given, affected issue/behavior links,
current evidence and numbers, and a review or supersede condition. Separate a
human-stated reason from an agent's inferred principle; never silently widen a
one-off “I don't want this” into a universal prohibition.

An issue/decision card presents a short plain-language explanation: what the
item is, why it is or is not active, what it unlocks, the evidence and metrics,
and the current decision. It provides a direct **Open file** action for the
selected issue, spec, or source path. One click opens that exact existing target
in the associated editor or its containing folder; it must not send the human
to search for an ID or path. If the target is missing, report the missing path
and keep the decision visible.

The active queue may retire a stale recommendation by marking its record
superseded or closed with the reason and replacement. Preserve the append-only
decision and evidence history. A recurring principle may be proposed after at
least two independent decisions with matching scope and supporting evidence;
show the contributing records and label it as an inference until reviewed.
An inferred principle never auto-rejects an issue or prevents an agent from
surfacing new contrary evidence.

Good events:

| Event | When | Required fields | Proves |
|---|---|---|---|
| `coord.preference.recorded` | a human preference/non-goal decision is recorded | `preference_id`, `context_id`, `scope`, `decision`, `issue_id` | the choice is linked to its exact source and scope |
| `coord.preference.opened` | the Open file action succeeds | `preference_id`, `target_kind`, `target_path`, `result` | the human reached the exact issue/spec/source file |
| `coord.preference.principle.proposed` | a reusable principle is surfaced | `principle_id`, `source_preference_ids`, `evidence_count`, `status` | the inference shows its supporting cases and review state |
| `coord.preference.superseded` | an active recommendation is retired or replaced | `preference_id`, `replacement_id`, `reason` | the active queue changed while history remains |

Bad event: `coord.preference.open_failed` identifies `preference_id`,
`target_path`, and `reason`; the card stays visible and must offer the exact
path for recovery instead of disappearing.

Accuracy indicators: 100% of recorded decisions link to a source context and
scope; 100% of Open file actions for existing checkout paths resolve to that
path; no inferred principle is applied as a hard rule without review; every
retired active recommendation keeps its original decision and evidence in the
history.

## Automatic efficiency and awareness proposals

The dev-loop, a reviewer, or any agent may open an `efficiency`/`performance`
issue from measured evidence:

- `PERFORMANCE_SPIKE`, frames over the 240 FPS budget, or a frame below 240;
- a dominant UI/network/render/ragdoll/animation scope;
- high offscreen work or unnecessary polling;
- avoidable build/test wait or a stale issue queue;
- a dominant work-session phase from `agent-coord work summary`, especially
  repeated `build_wait`, `test_wait`, `review`, or `blocked` time.

The issue must include the exact journal, build/generation, run, scope, frame
counts, work-session phase totals where relevant, expected improvement, risk,
and a pinned-run acceptance.

An agent that lacks information about game state, intent, ownership, or desired
behavior opens an `awareness`/`needs_info` issue with the exact question and its
impact. It does not guess. Awareness gaps go through the same triage, review,
deferral, and user-clarification loop.

Agents may propose improvements for any issue or any part of the repository.
While waiting for a build/test, they review or update these proposals; every
issue should receive periodic progress, evidence, or a reasoned deferral rather
than silently going stale.

## Relationship to build-friction

A build-friction issue is a self-improvement proposal about the development
system. It uses the same issue, task, review, deferral, and human-review loop.
The target is to reduce queue waits, DLL build time, EXE requirements, and
`change_to_evidence_ms` without weakening correctness or evidence.

## Boundaries

- No direct compiler, `build.py`, production, or deployment access.
- No silent change to `AGENTS.md`, build authority, pixel/game behavior, or
  packet formats.
- No lowering of a metric budget to make a build pass.
- No rewriting human quotes, prior interpretations, or append-only evidence.
- No model-specific assumptions or role assignment.

## Acceptance

- Any agent can open, triage, review, defer, plan, and close a proposal.
- A proposal can include evidence from isolated runs and other agents' reviews.
- The board shows proposed, under-review, deferred, approved, and rejected
  improvements.
- Time and age reports expose where agent time went; a time improvement names
  its baseline and target and never replaces the proof gate.
- A human can see the proposed solution, evidence for and against, tradeoffs,
  and the exact metric target.
- No proposal changes authority or production without human approval.
- A human can open an issue/decision card, understand its reason and evidence,
  and reach its exact issue/spec/source file with one direct action.
- Each proposed reusable principle links at least two independent decisions,
  is labeled as inferred until reviewed, and can be challenged by new evidence.
- A retired recommendation leaves the active queue but remains available in
  the append-only history with its outcome.

## Decision log

### 2026-12-06 — Record observable messages and user decisions

Decision: The shared brain should retain each exact outward human, agent, or contributor message once, with source identity and reference, and separately record interpreted recommendations, their evidence, the human's accept/reject/defer/modify decision, and the observed outcome. Repeated recommendations should point back to that decision and be raised again only when evidence or conditions change. Record tool/action events and explicit phase summaries; do not attempt to capture or reconstruct hidden model chain-of-thought. Provider/model and inference-time fields are optional and must be marked unavailable when the runtime does not expose reliable measurements.

Rationale: The user reports recurring advice that is not retained as a decision (for example, requiring an idle PC before testing), so later agents repeat it without showing whether it was followed or why. A durable ledger can make prior advice discoverable while preserving exact quotes and distinguishing evidence from an agent's recommendation. For game behavior, user-visible code-and-play checks establish whether the feature works; quiet, controlled runs are reserved for performance comparisons where host noise would confound measurements. Stable accepted behavior can then gain automated regression coverage to reduce repeated manual work.

Evidence/context: User context `ctx-d91b67620409`; related issues `issue-91e3384b219b` and `issue-89c11130189a`.

### 2026-12-07 — Explain human non-goals and open their evidence directly

Decision: show human choices as scoped, evidence-linked cards with a plain
explanation and a one-action link to the exact issue/spec/source file. Preserve
the human's words and reason separately from inferred patterns. Surface a
candidate principle only with multiple supporting decisions, and retire stale
recommendations from active work by superseding them without deleting history.

Rationale: repeatedly searching for the issue or file hides why work was
rejected and makes it easy to re-propose the same unwanted work. Direct access
and evidence make a choice understandable, measurable, and revisable.

Evidence/context: user context `ctx-555147e6b69e`; related issue
`issue-91e3384b219b`. Target behavior is specified; UI/runtime implementation
is not claimed.

### 2026-12-08 — Turn useful measurement suggestions into reusable principles

Decision: agents preserve a useful suggestion in the relevant issue, connect it
to its evidence and specification, and track its scope and review status.
Reports distinguish measured facts, derived quantities, assumptions, overlap,
and unknowns. When context is unclear, agents consult the current owner and
evidence first, make only a bounded inference, label it, and state a
disconfirming check. A one-off suggestion is recorded as a candidate; it is
generalized into a reusable inferred principle after at least two independent
supporting cases.

Rationale: a precise suggestion can expose a broader engineering rule, but
chat-only advice gets lost and unmarked guesses become mistaken for facts.
Capturing the source immediately while requiring repeated evidence before
generalization keeps useful ideas reusable and correctable.

Evidence/context: user request and build-measurement gap, issue
`issue-136d4553ff92`. This is a process principle; no automatic principle
inference implementation is claimed.

## Live performance investigations

For gameplay performance work, follow the [agent live performance loop](../../workflows/runtime-scenario-validation.md#agent-live-performance-loop). Reuse the root dev-loop's isolated scenarios and client AI controller, inspect matching journals, and repeat a pinned run after an evidence-backed fix. Keep runtime proof and human acceptance separate.

### Decision 2026-12-19 — Live performance evidence

For gameplay performance investigations, reuse an isolated dev-loop scenario, drive the client with the existing AI controller, compare expected and actual journal values, fix the first evidenced divergence, and repeat with regression assertions. The [workflow](../../workflows/runtime-scenario-validation.md#agent-live-performance-loop) describes the sequence. This follows the user request linked to issue-1c71e7c4bbfa. Keep visual acceptance separate from timing assertions.
