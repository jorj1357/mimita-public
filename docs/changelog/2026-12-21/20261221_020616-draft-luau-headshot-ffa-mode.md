# Draft Luau headshot FFA mode

## Task
- Session: work-9642f28eba1e
- Owner: lua-headshot-ffa
- Status: draft
- Context: ctx-ee4fea2407de

## Changes
- Added docs/specs/gamemodes/headshot-ffa-luau.md.
- Captured proposed rules, ownership, open decisions and runtime acceptance.

## Decision record
- Problem and evidence: User requested a Luau-authored competitive FFA mode. Existing Luau documentation describes native capability ownership.
- Options considered: A native-only mode was rejected because it would limit mode authoring. Direct script ownership of simulation was rejected because it would duplicate engine authority. A Luau rules layer using shared engine owners was chosen.
- Why: Editable rules can reuse authoritative gameplay systems.
- Falsifiable check: Eligible confirmed head events produce one score each, ineligible events produce none, and mode overrides clear on exit.
- Rollback: Remove the new draft specification.

## Validation
- Documentation only. No build or runtime proof was performed.
- Presentation, movement policy and capability availability remain open for review.
