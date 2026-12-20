# NPC Luau execution plan

- Session: session-a862aa38352c
- Owner: codex-npc-execution-plan
- Status: documentation complete

## Work

Added `docs/handoffs/2026-12-19-npc-luau-execution-plan.md` and linked it
in the discussion of `issue-b3d7a9a0efb8`. The checklist reuses the existing
NPC and Luau specs and historical audit.

## Decision record

The existing issue and handoff contain planning evidence, but the user asked
for a clear ordered execution path. A new behavior spec would duplicate the
existing ownership contract. The chosen checklist links to that contract and
records phase-specific proof. Check that each completed phase links to pinned
runtime evidence before marking it done. Remove the new handoff and append a
correction to the issue if the checklist is superseded.

## Specification review

Reviewed `docs/skills/spec-behavior-review-v1.md` against the NPC and Luau
specs. The source audit is historical and requires rechecking. No new behavior
authority was introduced. The native goal override can precede a script goal.

## Validation

Coordination edit commit, context intake and issue suggestion returned success.
No gameplay code changed. No build, runtime proof or human acceptance was run.
