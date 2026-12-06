# Spec-first workflow

Status: normative workflow for multi-pass, networked, batched, or cross-owner
work. Gate: `AGENTS.md` section 0e.

## Purpose

Keep design knowledge out of transient chat. A design discussion is not done
until the decision is written where the next agent will read it: a spec, an
issue, or the coordination brain. The prompt plugin already stores every user
message verbatim in the shared brain; this workflow covers the **interpreted**
decision and its rationale.

## When it applies

Use it when a change spans more than one pass, tick, frame, process, or
subsystem, or crosses owners. Examples: networking, batching, replication,
snapshot layout, queues, multi-stage pipelines, shared state, protocol changes.

A one-pass local edit does not need a new spec, but it must still follow the
specs it touches.

## Steps

0. **Trace the behavior to a rule**
   - Name the behavior and the rule id that owns it. Read that rule's good/bad
     events, numbers, and falsifier before touching code.
   - If no rule owns it, the work starts as spec work: write or amend the rule
     first. Record the rule id in the build note, changelog, and behavior source
     header. One visible quantity has one sampled source; a second code owner
     computing the same quantity is a spec gap, not a tuning problem.
   - Worked example (2026-12-06): the Payload cart was drawn at one pose,
     blocked actors at the newest pose, and was pushed by a third server rule.
     No rule owned the pose, so three plausible local decisions survived. The
     fix started with `docs/specs/networking/replicated-entity-pose.md`, not with
     code.

1. **Capture**
   - The user message is already in the shared brain with a context id.
   - In the same activation, write the decision into the relevant spec's
     `Decision log` with date, decision, rationale, and the context id or issue
     reference. If no spec fits, append it to the issue (or create one).
   - Rule: no design decision stays only in the conversation.

2. **Draft**
   - Create or update a spec under `docs/specs/<area>/<name>.md`.
   - Required sections: see `docs/specs/README.md`. At minimum: purpose, scope
     (including what it does NOT own), terms, evidence contract, current
     state/facts, design, ordering/authority rules, failure modes, performance
     budgets, acceptance, history (regressions and attempts), open decisions,
     review checklist, migration phases, decision log.
   - Mark status `DRAFT — for review. No implementation is authorized.`

2b. **Events first**
   - Before the design details, write the **evidence contract**: the events that
     fire when the behavior is good, the events that mean it is bad or
     inaccurate, and the numeric accuracy indicators.
   - An event is the proof that the spec is implemented. If the behavior cannot
     be observed through bounded events, the spec is not done.
   - Treat the spec as a magic wand: state the desired behavior and its proof;
     engineering finds the best mechanism. A 1:1 implementation with all good
     events present and no bad events must produce the desired behavior. If it
     does not, the spec is wrong.

3. **Review**
   - Read the companion specs and code named in the review checklist.
   - Surface every open decision when the spec is discussed; resolve it **in
     the spec**, not in chat; record each resolution in the Decision log with
     who agreed and the evidence.
   - Debate in the issue thread; the spec is the summary of what was agreed.

4. **Agree**
   - Change status to `TARGET CONTRACT` (or `AGREED`) only when every open
     decision is resolved and the owners named in the spec have agreed.
   - Link the issue/task and the spec path.

5. **Implement in phases**
   - Each phase in the spec's migration plan is its own change.
   - Do not implement ahead of the agreed spec; if reality differs, update the
     spec first and explain why.
   - Keep the tree buildable, authority unchanged unless the spec says so, and
     measure each phase.

6. **Prove and keep current**
   - Attach pinned runtime evidence to the acceptance section.
   - When behavior changes, update the spec in the same change. Spec drift is a
     defect.

## Decision log format

```markdown
### 2026-11-29 — <short decision>
Decision: <what was decided>.
Rationale: <why>.
Evidence/context: <issue id, context id, run/build id>.
Agreed by: <owners>.
```

## Spec quality bar

A good spec is "beyond unlikely" to be interpreted two ways:

- Every desired behavior has a bounded good event that proves it.
- Every failure has a bad event or accuracy indicator.
- Every owner, ordering rule, and failure path is named.
- Regressions, rejected attempts, and what works now are recorded so the next
  agent does not repeat them.
- If the spec were implemented 1:1 and all good events were seen with no bad
  events, the behavior would be observed and felt. If that is not true, the
  spec needs editing.

## Anti-patterns

- A behavior change with no owning rule id or evidence contract.
- Two code owners computing the same visible quantity.
- A design decision that exists only in chat or a prompt.
- Implementing a multi-pass change before the spec is agreed.
- A spec that describes a different thing than the code does.
- Re-opening a settled decision in chat without recording the new decision and
  its evidence in the spec.
- New packets, queues, or pipelines added without the companion owner's review.
