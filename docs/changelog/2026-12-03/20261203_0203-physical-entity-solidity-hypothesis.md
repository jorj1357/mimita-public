# PhysicalEntity solidity hypothesis

**Date:** 2026-12-03
**Issue:** `issue-e5a086b0a441`
**User report:** appended verbatim to the issue discussion.

## Finding

The current `PhysicalEntity` model has motion and collision-shape types, mass,
inertia, friction, restitution, and a shared contact solver. Vehicle chassis are
configured as dynamic boxes. No separate solid/soft toggle was found. World
contacts are collected and position-corrected before a clustered sequential-
impulse solve; vehicle wheel support remains a separate raycast/suspension path.

A weakness in the shared solver could affect both cars and crates, while wheel
landing and wall-support failures may still belong to `VehicleSystem` or to the
interaction between the two owners. This remains a hypothesis pending a
creator-driven trace; no source or runtime behavior was changed or proven.

## Evidence and limits

- Read-only inspection: `physical-entity.h`, `physical-entity.cpp`, and
  `vehicle-system.cpp`.
- `evidence-watch` in the preceding comparison found no live process; no game
  was controlled or tested in this follow-up.
- No build or automated test was run.
