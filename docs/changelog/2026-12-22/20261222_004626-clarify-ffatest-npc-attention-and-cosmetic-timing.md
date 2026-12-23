# Clarify ffatest NPC attention and cosmetic timing

- Task ID: work-bbb5f8da0439
- Session ID: work-bbb5f8da0439
- Owner: ffa-targeting-review
- Issue: issue-66dded389b23
- Status: specification updated; implementation and runtime proof pending.

## Requested behavior

NPCs should participate with humans and other NPCs. They should choose a
random eligible opponent when idle and retain a human attacker when another
participant subsequently damages them. Cosmetic tracer appearance and client
tick delay should be editable. Context: ctx-6b8bd62512aa.

## Decision record

- Problem and evidence: the user reports NPCs do not engage them. Recent
  dev-loop state points to current/funworld3, with native process liveness
  unverified, so it does not prove ffatest behavior.
- Options considered: unconditional target switching would lose the requested
  human focus. Coupling cosmetic delay to outcomes would change game rules.
- Chosen direction: document target retention and independent cosmetic timing
  in the ffatest specification under R-HEADSHOT-06 and R-HEADSHOT-07.
- Falsifiable check: a matching runtime run shows eligible human and NPC
  participation, retention across third-party events, and cosmetic delay
  without a change to authoritative outcomes.

## Changes and validation

Updated docs/specs/gamemodes/headshot-ffa-luau.md and linked the clarification
to the existing issue. No source or configuration changes or runtime proof
were made. The live report remains unverified for ffatest.
