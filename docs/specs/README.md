# Specs: standard, template, and proof contract

Status: normative. Gate: `AGENTS.md` section 0e. Workflow:
`docs/workflows/spec-first.md`.

## Why specs exist

Chat with an AI is transient: it is only knowledgeable in that conversation.
Specs are the durable memory and the agreement between owners. If a design
decision exists only in chat, it does not exist. The prompt plugin stores every
user message verbatim in the coordination brain; the interpreted decision must
live in a spec (or an issue when no spec fits).

## Spec as a magic wand

A spec states **what should be true and how we will see it**. Engineering
chooses the mechanism. Internals may change freely as long as the observable
event contract and acceptance hold.

**Definition of implemented:** if the spec is implemented 1:1, every good event
is seen with the expected fields, no bad event appears outside the defined
failure path, and the desired behavior is observed and felt. If that is not true
after a 1:1 implementation, the spec is wrong and must be amended — not
explained away.

### Target behavior never carries a deferral

Write the complete intended behavior as the normative target, as if it will be
implemented exactly. Do not put implementation status, a missing capability,
"future work", "next slice", or "after X" into the desired behavior in a way
that makes the feature optional or narrows the finished result. A spec may
define the order in which behaviors interact, but it does not schedule or defer
part of its own target. Put current gaps, dependencies, implementation steps,
timestamps, commits, and proof status in the linked issue and evidence records.
The issue tracks progress toward the target; it does not rewrite the target to
match what has landed so far.

Decision (2026-12-08, user context `ctx-73ae6c7ee174`): the spec is the exact
ideal behavior; issues describe dated implementation gaps, dependencies, and
the ordered work needed to reach it. Rationale: language such as "do this after
X" inside a target had been treated as permission to defer the behavior.

## Spec quality loop (mandatory)

A spec is not a description of the current code. It is the desired behavior plus
the events that prove it. Before implementation, the agent MUST answer:

1. What does the current spec say?
2. What is wrong, missing, or contradictory to the user's intent?
3. What is the smallest spec change that makes the intent unambiguous?
4. What good events prove the intended behavior happened?
5. What bad events prove it did not?
6. What observation or number would falsify the spec?

After implementation:

7. Compare the observed events to the spec. If they disagree, amend the spec
   first, then the code. Do not silently change behavior and leave the spec stale.

The answer belongs in the spec (Decision log or a rule block) and in the
changelog Decision record. Chat alone is not the record. The first implementation
of the lint and index is tracked by `issue-b40f1851af88`.

### Rule trace (mandatory)

Before editing behavior, name the rule id that owns it and read that rule's
evidence contract. A behavior that no rule owns is spec work first. Every build
note, changelog, and behavior source header carries the rule id; a source change
with no rule id is incomplete. One visible quantity (pose, position, state,
score) has one sampled source and one owner: two code owners computing the same
visible quantity is a spec gap, not a tuning problem.

When a quantity (for example a replicated entity pose) is consumed by several
features, the rule states which single sampled value they all consume. The proof
is an event that compares the consumers; if no such event exists, the rule is not
implementable as written.

## Rule format and lint contract

A normative rule MUST have a stable id and a machine-readable header. Prose stays
natural language; the header is what the lint reads.

| Field | Meaning |
|---|---|
| `Status` | `draft`, `active`, `superseded`, or `open`. Only `active` is normative. |
| `Applies` | Mode, feature, or owner scope. |
| `Owner` | Spec owner plus the code owner path/function. |
| `Supersedes` | Rule id replaced by this rule, or `-`. |
| `Last reviewed` | Date of the last intentional review, not the last typo fix. |
| `Numbers` | Config keys that own every numeric value; no hidden literals. |
| `Good events` | Events and fields that prove the rule worked. |
| `Bad events` | Events and fields that prove it failed. |
| `Falsifier` | The observation that would prove the rule wrong. |

Example:

```md
### R-PAYLOAD-NPC-01 - Cart is home

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | payload | npc-behavior; `src/npc/npc.cpp` | R-PAYLOAD-NPC-00 | 2026-12-06 |

Every living payload NPC's home target is the cart's current position. The NPC
MUST seek it continuously. It MUST NOT treat the cart as reached at the centre;
normal collision resolves contact.

Numbers: `cart_seek_epsilon_m` (`config/gamemodes/payload.json`).

Good events: `payload.npc-home` with `in_volume=true` or `contact=cart`.
Bad events: `payload.npc-home` with `goal=KillTarget` while `in_volume=false`.
Falsifier: an NPC parked under the cart for more than 5 s with no contact or
return event.
```

The prose is for people. The header is for the lint. A rule without a header is
a note, not a rule.

### Spec lint (`devscripts/spec-lint.py`)

The lint MUST check, in order:

1. every `active` rule has a unique id, owner, numbers, good events, bad events,
   and a falsifier;
2. every `Numbers` key exists in `config/` and uses the declared value;
3. every event named by an active rule exists in `src/`; every event emitted by
   the owning feature is named in a spec;
4. every `Supersedes` target exists and is `superseded`;
5. no two active rules give the same config key different values;
6. no active rule contradicts another active rule in the controlled vocabulary
   (`travel`/`aim`, `inside`/`outside`, `always`/`never`, `visible`/`same level`,
   `all`/`some`); a contradictory pair is a failure, not a warning;
7. a rule edited after `Last reviewed` is flagged `stale-review`.

An intentional exception MUST be written as `Exception: <reason>` in the rule.
The lint accepts it and the index shows it. No silent exceptions.

A rule that describes an agreed target before the event or config lands MAY
declare `Pending: <issue-id>`. The lint reports the missing event/config as
`pending`, not a failure, and the index shows the known gap. A `Numbers:` key
prefixed `proposed:` follows the same rule. Pending is not a permanent
exemption: the owning issue must land the event or config, then the `Pending:`
line is removed.

### Authority, freshness, and the generated index

Authority comes from `Status` and `Supersedes`, not from edit time. A newer edit
is a review signal, never an automatic override.

- `active` is the current contract.
- `superseded` is history; it is never normative.
- `draft` is not implemented.
- `open` is a decision that blocks agreement, not reading.

`devscripts/spec-index.py` generates a read-only index from the repo:

| Rule | Status | Owner | Last touched | Last reviewed | Events | Flags |
|---|---|---|---|---|---|---|

`Last touched` comes from Git. `Last reviewed` comes from the rule header. The
index is generated, not hand-edited. A wiki or dashboard MAY render it; it MUST
NOT become a second editable source.

### Where specs live

Specs live in `docs/specs`. A source file MAY carry a one-line pointer:

```cpp
// Owner spec: docs/specs/gamemodes/payload.md#R-PAYLOAD-NPC-01
```

A source file MUST NOT contain the only copy of a normative rule. Code comments
describe implementation; the spec describes desired behavior.

### Decision record

Every source or config changelog MUST include a Decision record: the problem and
observed evidence, the options considered and why rejected alternatives were
rejected, the chosen option, why it was chosen, and a falsifiable check. The
durable design decision lives in the relevant spec's Decision log; the changelog
links to it. `python devscripts/changelog.py --validate <changelog>` MUST pass
before completion.

## Required sections

1. Purpose, scope, and what the spec does **not** own.
2. **Evidence contract** — the events that must fire for good behavior, the
   events that mean bad behavior/inaccuracy, and the accuracy indicators. This
   comes before the design details.
3. Current state/facts the spec must respect.
4. **Existing owners / reuse map** — exact code owners (file/function) that
   already exist for this behavior, or an explicit statement that none exist.
   This is required so an agent does not re-implement a path that is already in
   the tree. Name the file and function; do not write "search for it".
5. Terms.
6. Design/desired behavior (mechanism may change; outcomes may not).
7. Ordering, authority, and ownership rules.
8. Failure modes and explicit overflow/recovery behavior.
9. Performance budgets and measurement method.
10. Acceptance expressed as the event contract plus observed behavior.
11. History: related regressions, what was tried, what did not work, what works
    now.
12. Open decisions. They stay in the spec. Every agent MUST surface any open
    decision when reading, discussing, or changing the spec, and resolve it in
    the spec (never only in chat). An open decision blocks calling the spec
    agreed, not reading or implementing a later phase.
13. Review checklist naming the companion specs and code.
14. Migration phases, each independently buildable and provable.
15. Decision log (date, decision, rationale, context/issue id, agreed by).

## Proof visibility

A test that claims user-visible behavior MUST run with the client visible unless
the user or the spec explicitly authorizes headless. Headless is for isolated
logic, serialization, performance, or harness checks; it is not visual or
behavior acceptance. Record the run's visibility and journal path. A headless run
started by mistake is stopped and never cited as acceptance.

## Event standard

Every spec must name events for:

- **good**: the expected behavior happened (with the fields that prove it),
- **bad**: the behavior is wrong, stale, regressed, or too expensive,
- **accuracy**: numeric comparisons that must hold (error, lag, count, rate).

Events are bounded: change-edge, sampled, or 1 Hz aggregate. Never one per
frame or per hit. Use the common envelope in
`docs/specs/networking/network-event-contract.md`.

If an event cannot be produced, the spec is not implementable as written; edit
the spec first.

## Worked example

`docs/specs/networking/npc-damage-batching.md` — single-clock NPC health,
good/bad events, accuracy indicators, history, open decisions.

## Template

```markdown
# <Title>

Status: DRAFT — for review. No implementation is authorized.
Owner: <owner>. Companions: <links>.

## Purpose
## Scope / does not
## Spec as a magic wand
## Evidence contract
### Good events
| Event | When | Fields | Proves |
### Bad events
| Event | When | Fields | Means |
### Accuracy indicators
## Current state (facts)
## Terms
## Rules
<!-- One header + prose block per normative rule; see "Rule format and lint contract". -->
## Design
## Ordering / authority / ownership
## Failure modes
## Performance budgets and evidence
## Acceptance
## History: attempts and related regressions
## Open decisions
## Review checklist
## Migration phases
## Decision log
```
