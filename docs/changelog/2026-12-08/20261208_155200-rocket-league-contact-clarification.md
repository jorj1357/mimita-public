# Rocket League contact and readability clarification

## Task

- Session ID: session-75dc8e290514
- Date: 2026-12-08
- Issue: `issue-76c1a6c2ff82` (Rocket League backlog); related process issue `issue-fdaeea93b8bb`
- Scope: capture clarified F prompt policy, boost-effect readability, car-first physics order, and wheel-contact adhesion rules

## Work performed

- Added `rl-car-contact-first` as an unowned P0 task ahead of the prior backlog tasks. It covers continuous real wheel contact during boosted wall climbs, immediate release with zero wheel contacts, the existing adhesion-force audit, and natural rear-wheel/roof settling.
- Added dependencies so the other Rocket League backlog slices, including ball authority, follow the car-contact slice.
- Updated `docs/specs/vehicles/rocketsim-parity.md`: only current real wheel contacts may produce adhesion, only on walls/ceilings; no grace timer, remembered normal, chassis-only contact, or nearby-surface pull. Floor contact remains ordinary wheel/suspension behavior. The same contract requires a boosted wall climb to keep real wheel contact continuously.
- Updated `config/effects/vehicle-boost.json` alpha from 0.35 to 0.25, within the user's suggested 0.2–0.3 range. This is reversible and remains configuration-owned.
- Added a Vehicle Arena readability decision with a visible-review acceptance condition. The exact boost visual must be confirmed in `rl_arena` before any pad-specific rendering change.
- Linked the clarification to the separate requirement-to-implementation investigation. The F key remains the enter/exit action; only its default GUI prompt visibility is meant to change for Vehicle Arena Rocket League readability.

## Decision record

- Problem: the prior backlog put ball authority first, while the current user clarification prioritizes car contact and landing. The local 1:1 spec also permits a full-strength wheel grace and chassis-only fallback, which conflicts with the new wheel-contact-only requirement. The boost effect was alpha 0.35 and the user asked for a more translucent visual.
- Options considered: retain ball-first ordering and defer the car issue; increase sticky force to keep the car on walls; remove all adhesion; or make current wheel contact the sole adhesion source on walls/ceilings and put that slice first. Retaining ball-first contradicts the clarified priority. Increasing force before tracing its source would mask missing wheel contact. Removing adhesion entirely exceeds the user's request, which allows wheel-based wall/ceiling stickiness if needed.
- Chosen: car contact/landing first; audit the existing force before tuning; permit adhesion only from current real wheel contacts on walls/ceilings; set boost effect alpha to 0.25 as a reversible midpoint in the requested range; retain F input while hiding only its prompt by default.
- Falsifiable check: in a pinned visible `rl_arena` run, a boosted climb must show continuous real wheel-ray contact, no adhesion force on any tick with zero wheel contacts, and immediate release after a jump. Record first rear-wheel contact through stable support and separately verify roof rest. The live journal and creator review must be linked before claiming behavior proof. A visible review must also confirm boost readability at alpha 0.25 and confirm F still enters/exits while the prompt starts hidden.

## Evidence and limits

- Source/spec triage found an existing RL-specific contract permitting `wheel_grace` and `chassis_contact` force sources in `docs/specs/vehicles/rl-freeplay-1to1.md`. That file appeared in another agent's active paths; the agent was notified, and it has not yet been edited in this session. The issue records the conflict. Align that detailed evidence contract before implementing the behavior.
- The latest visible run inspected in the previous intake did not include a controlled wall climb, jump release, rear-wheel landing, roof rest, or F press. This session adds no runtime proof and no human acceptance.
- The current boost alpha was read directly from `config/effects/vehicle-boost.json` before changing it. Config hot reload and the visual result were not exercised.
- No build, test, game launch, or process control was performed.

## Files and records

- `docs/specs/vehicles/rocketsim-parity.md`
- `docs/specs/gamemodes/vehicle-arena.md`
- `config/effects/vehicle-boost.json`
- `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md`
- `docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md`
