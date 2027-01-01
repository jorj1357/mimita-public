# Heavy rope constraints and spawn overlay

## Task

Investigate the reported deleted spawn markers and the hanging Part that
disappeared in Play Test. Preserve the user's live project and demonstrate
the corrected rope behavior through an isolated client.

## Changes

- `src/debug/debug-visuals-scene.cpp` reads the complete spawn manifest for
  inherited debug markers, excluding disabled, deleted and orphaned entries.
- `src/physics/constraints/constraint-system.cpp` solves finite positive
  inverse effective masses even when the body is very heavy.
- `docs/specs/entity-editor/entity-editor.md` records the heavy-rope contract.
- Evidence is in
  `docs/evidence/live-parts/20270101-heavy-rope-and-spawn-overlay.md`.

## Validation

Generation 1794 verified save/reopen and authored spawn selection in
`20270101_144535`. Generation 1795 verified 75 active unpaused rope samples
in `20270101_145240`, maximum 20.2188625 m for a 20 m rope. The separate
playground is open in editor simulation. Player impacts, controlled collision
comparison and human visual acceptance remain unverified.

## Decision record

The live heavy sphere exceeded its rope length by more than 23 m. The solver
used a geometric epsilon to reject its small inverse mass. Raising the
tolerance would hide the failure. Changing mass or density would alter the
authored simulation. The chosen finite-positive check preserves the requested
mass and existing solver ownership. It is falsified if the same saved sphere
exceeds 20.25 m on the 20 m rope during active Play Test. The spec decision is
under R-MAP-EDITOR-CONSTRAINT-01. Spawn overlay decisions follow
R-MAP-EDITOR-DELETE-03.
