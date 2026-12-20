# Luau animation ownership specification

## Decision record

Problem and evidence: The user wants authored animation behavior in Luau. The
current animation runtime selects and composes poses in
`src/entities/player-animation.cpp`, with JSON profiles and clips.

Options considered: Keep all behavior in C++ (requires builds for policy edits).
Move all math and rendering into Luau (duplicates native mechanisms and
increases per-frame execution risk). Expose native primitives and let Luau
compose poses (chosen).

Decision: Record R-ANIM-LUA-01 in
`docs/specs/animations/animations.md` and track implementation in
`issue-aba1be512746`. This preserves a single pose owner while allowing
creator-authored behavior and keyframes to be edited live.

Falsifiable check: A script-only change modifies the arm layer while walking,
with no native rebuild. At full weight the specified arm orientation remains
within 1 degree across gait phases. Invalid edits preserve the last valid
revision.

## Work completed

Added the ownership rule, proposed event contract, illustrative Luau policy,
and ordered implementation tasks to the issue.

## Evidence

Source documentation and coordination records updated. No runtime
implementation, build, or visual validation was performed. The illustrative
API is not available in the game yet.
