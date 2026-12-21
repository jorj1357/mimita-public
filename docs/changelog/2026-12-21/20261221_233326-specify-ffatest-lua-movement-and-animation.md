# Specify ffatest Lua movement and animation

## Task
- Session: work-b801ae7c2889
- Owner: ffatest-lua-presentation
- User context: ctx-8609dc495549
- Related issue: issue-66dded389b23

## Changes
- Added proposed rules R-HEADSHOT-08 through R-HEADSHOT-10 to the ffatest spec.
- Appended the requested direction and proof expectations to the issue.

## Decision record
- Problem: ffatest currently selects movement and FOV from JSON; the user wants
  Lua control and distinct, stable animation with the same body meshes.
- Options: Editing global defaults would affect other modes. Replacing the
  physics and pose engines in Lua would duplicate shared authority. A scoped
  Lua policy through existing owners is proposed for review.
- Why: It keeps tuning editable while preserving prediction and pose ownership.
- Falsifiable check: A live Lua edit changes only ffatest movement, FOV and
  clip selection, with matching server/client policy and restoration on exit.
- Rollback: Revert the proposed documentation extension.

## Validation
- Source inspection only. No engine change, build or runtime proof was made.
- Exact tuning values and clip choices remain open.
