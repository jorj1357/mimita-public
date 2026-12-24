# Investigate editor block depth ordering

## Scope

Recorded issue `issue-f687662085cb` with the original user report. No renderer or configuration changes were made.

## Decision record

### Change: Record evidence before changing rendering

- Problem and observed evidence: Run 20261223_033855/client-03 reports overlay fade samples, but has no per-pixel depth evidence. The working rpg2012 map has opaque bluebrick walls.
- Options considered
  1. Change global depth or blend settings. Rejected because the cause is unconfirmed and other rendering could break.
  2. Record the issue and try an isolated reproduction. Chosen to separate world geometry from overlays.
- Why this option: It preserves the reported behavior and avoids changing shared rendering without proof.
- Falsifiable check: A reproduction with the rpg2012 working map must show the rear wall visible through an opaque foreground surface and identify the responsible draw state.
- Rollback: Remove this investigation record if the intake is superseded. No code was changed.

## Evidence

- Original journal: `logs/2026-12-23/20261223_033855/client-03/events.jsonl`.
- Isolated run 20261223_202322, generation 1536, entered the editor on dust2cyberiav4. The reported wall was absent and the defect was not reproduced.
- Framebuffer capture: `logs/2026-12-23/20261223_202322/client-01/screenshots/1849-depth-order-investigation.png`.
- The isolated run was stopped through the dev-loop. Further reproduction and visual acceptance remain open.
