// 2026-12-13 21:15 UTC
/* purpose
* continue the read-only native vehicle physics parity comparison with pinned CatSim and reproducible scalar experiments
* update accumulated findings with source-level evidence and a prioritized, falsifiable implementation plan
*/

# Native physics parity: pinned scalar differential pass

## Task

- Owner: physics-parity-differential
- Status: Research increment complete; implementation remains unclaimed and unproven.
- Date: 2026-12-13
- MiMITA base revision: `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8`
- RocketSim: `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`
- CatSim: `9496c6f23892ead69f1cb78013b99ec187ee703b` (`v0.1.3`)
- Bullet: vendored Bullet 3.24 tree pinned inside the RocketSim revision above.

## Evidence and artifacts

- Read the existing accumulated parity README and the three vehicle specifications named by the task.
- Read CatSim scalar wheel operations through immutable source pages; local CatSim clone path is missing and shell DNS prevented a local clone. Exact source permalinks are preserved in the source comparison report.
- Added the standalone standard-library script `docs/research/physics-parity/experiments/physics_differential.py` and retained its deterministic per-case JSON plus summary Markdown under `docs/research/physics-parity/results/`.
- Executed 1,728 suspension cases, 32,768 ray-pattern cases, 2,000 friction impulse cases, and 600 powerslide curve cases. Internal assertions check the low-dot branch, CatSim/RocketSim scalar equality, and matched-effective-mass friction algebra.
- Found a source-level suspension relative-velocity branch difference; source-level three-ray support and friction effective-mass lever differences; and local powerslide curve input differences from velocity sampling point. Matched scalar friction impulse equations agree to floating-point precision when fed identical intermediates.
- The linear impulse ordering toy case is commutative; this does not prove full control-stage ordering has no state-dependent effect.
- No live run, gameplay change, integration, or build was performed. Formula differences are not claimed to be runtime defects.

## Decision record

Problem: source parity needs reproducible numerical outputs without violating the read-only physics research scope.

Options considered:

1. Integrate RocketSim/Bullet and compare runtime — rejected because this task explicitly prohibits integration and source evidence does not establish a need.
2. Modify MiMITA physics or ask for a build — rejected because the assignment is read-only and numerical source comparison can be done offline.
3. Preserve pinned source mappings, scalar reductions, outputs, confidence limits and proposed live proof for a later implementation owner — chosen.

Why chosen: it resolves several source uncertainties while keeping formula evidence distinct from gameplay proof and avoids touching unrelated dirty work.

Falsifiable check: rerun the standalone script and compare regenerated JSON case counts and outputs; then, only in a separately authorized implementation task, test P0 threshold alignment and the prioritized wheel/landing/wall/powerslide scenarios with identity-pinned runtime evidence.

## Next work

Follow the P0-to-P3 table in `docs/research/physics-parity/source-differential-2026-12-13.md`. First candidate is the low-dot relative-velocity branch. Before implementation, measure actual Octane inertia and capture a live matched trace; do not treat the illustrative friction tensor or scalar wheel-load examples as tuning values.

## Non-actions

No gameplay C++ or configuration was modified. No compilation, game build, or runtime process control was requested or performed. No physics engine was integrated.
