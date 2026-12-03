# RocketSim source comparison and behavior plan

**Date:** 2026-12-02
**Issue:** `issue-e5a086b0a441`
**User report:** appended verbatim to the issue discussion.

## Work completed

- Compared RocketSim source at commit `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` with MiMITA's current vehicle and shared physical-entity paths.
- Updated the parity contract with the creator's confirmed dynamic two-wheel behavior, zero wheel-ground rebound, the all-four-wheel ball-contact exception, and temporary surface stickiness that eventually loses to gravity.
- Expanded the persistent recovery plan with source facts and a compare -> trace -> one fix -> visible human review sequence.
- Corrected the plan's initial assumption: MiMITA already implements a RocketSim-style sticky force. No source code was changed.

## Source findings and limits

- RocketSim applies a central force while a wheel has arena contact. Its scale depends on driving state and contact orientation; its public constants distinguish car-ball restitution (0.0) from car-world restitution (0.3).
- MiMITA has a similar temporary wheel-contact force, but uses its own direct-impulse suspension and shared `PhysicalEntity` contact solver. The differences are hypotheses to inspect, not confirmed causes.
- MiMITA's current RL ground-jump reset treats three wheel contacts as grounded. Its ball flip-reset check uses four wheel-center distances within ball radius + 0.30 m. The source-level comparison identifies these as candidates against the creator's four-wheel contact requirement; the precise meaning of the stated ball “bounce” remains open.
- `evidence-watch list --json` found no live game process. No runtime, visual, human-driving, build, or automated test proof was produced.
- The working vehicle source already contained unrelated uncommitted edits; those were left untouched.
- Focused `git diff --check` passed, with only a line-ending warning from the pre-existing issue document.
