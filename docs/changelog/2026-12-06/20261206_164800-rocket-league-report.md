# Rocket League physics report recorded

## Request and changes

The creator reported a higher camera, a full-throttle no-boost powerslide approaching a full turn, floaty ball motion and frequent client/server corrections, persistent edge/corner settling failures, incomplete wheel support on landings, and front-wheel detachment during wall climbs. They asked to preserve currently accepted behavior, add observable evidence and a repeatable edge/corner landing scenario, and prioritize physics before NPC work.

- Preserved the complete verbatim report as user context `ctx-b13bfaed5fb9` and appended it to `issue-9a83c12db29a`.
- Added an issue discussion proposal that orders reproduction and diagnosis without assuming larger wheels or fixing numeric thresholds before creator review.
- Recorded the physics-first priority and preservation constraint in `docs/specs/vehicles/rocket-league-recovery-plan.md`.

## Decision record

- **Problem/evidence:** The report describes recurring edge/corner settling and partial wheel-contact failures, wall contact loss, floaty ball motion after server correction, and requests physics work before NPC behavior. It asks for better events and scenario-based landing checks. This documentation pass performed no runtime reproduction or source diagnosis.
- **Options considered:** (1) Change wheel size, restitution, adhesion, or reconciliation immediately; rejected because the report does not identify the first incorrect state or owner, and numeric physics changes require measured evidence and creator review. (2) Record only an issue comment; rejected because the user also set durable work order and regression-preservation direction that belongs in the recovery plan. (3) Record the exact report and order the next investigation while leaving causes and thresholds open; chosen because it makes the request actionable without changing behavior.
- **Chosen option:** Attach the exact report to the current physics issue, preserve its wording in shared context, and update the recovery-plan decision log with physics-before-NPC priority and a guard to preserve accepted behavior.
- **Falsifiable check:** Verify `ctx-b13bfaed5fb9` links to `issue-9a83c12db29a`, the issue contains the verbatim report and proposed diagnostic order, and the recovery plan records the same priority. Before calling any behavior fixed, reproduce the route in a pinned run, inspect landing/contact/reconcile events, and compare preserved drive/wall/landing behavior on the candidate.

## Validation and limits

- Documentation and issue linkage inspected in the working tree; `git diff --check` and changelog validation are recorded after execution.
- No code, config, build, test run, runtime, or human driving acceptance was performed.
- Current symptoms remain reports, not newly verified runtime facts. Detailed numeric acceptance remains open for creator review.
