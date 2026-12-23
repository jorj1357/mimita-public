# Prepare Lua player and NPC motion handoff

## Task
- Session: work-93d37e1d8886
- Owner: lua-motion-handoff
- Issue: issue-f7861e3563d0
- Context: ctx-96ad59c1666b

## Changes
- Added docs/specs/movement/luau-player-npc-motion.md.
- Added docs/workflows/luau-player-npc-motion-handoff.md.
- Created the capability issue with six ordered tasks and marked it plan ready.
- Linked the ffatest and animation issues for coordination.

## Decision record
- Problem: Player and NPC motion and animation need a common Luau authoring path.
- Options: Extending global presets risks changing other modes. A separate
  script-owned physics or pose engine would duplicate existing owners. The
  proposed scoped integration reuses shared simulation and pose evaluation.
- Why: Creators can edit policies and clips while keeping prediction consistent.
- Falsifiable check: Live edits change ffatest movement, FOV and animation
  for players and NPCs, with matching authority and safe rollback.
- Rollback: Revert the new documentation and issue additions.

## Validation
- Issue readiness passed 10/10 with six tasks and state plan_ready.
- Documentation only. Implementation, runtime proof and human review remain.
