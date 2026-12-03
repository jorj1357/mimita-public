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
