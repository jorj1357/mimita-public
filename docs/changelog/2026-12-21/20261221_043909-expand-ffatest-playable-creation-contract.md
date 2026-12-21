# Expand ffatest playable creation contract

## Task
- Session: work-6837fa9643af
- Owner: ffatest-handoff
- Status: documentation and issue handoff complete
- User context: ctx-33b684b31f0e

## Changes
- Expanded docs/specs/gamemodes/headshot-ffa-luau.md with the playable target,
  match phases, virtual balance values, NPCs, movement, live edits and proof.
- Added docs/workflows/ffatest-code-agent-prompt.md for the coding agent.
- Updated issue-66dded389b23 with the scope, four ordered tasks and dependencies.

## Decision record
- Problem and evidence: The prior draft lacked the concrete ffatest acceptance
  destination and the user supplied detailed requirements in ctx-33b684b31f0e.
- Options considered: A second issue was rejected because an existing issue
  already tracks headshot FFA. Implementing immediately was rejected because
  this request asks for a spec and agent handoff and capabilities remain unaudited.
  Expanding the existing spec and issue was chosen.
- Why: The next agent can trace one target and identify missing engine support.
- Falsifiable check: The issue leads to a complete capability audit and a real
  My Creations > ffatest run with human and NPC proof against the spec.
- Rollback: Revert only this session's documentation and issue additions if needed.

## Validation
- Verified task dependencies were recorded and released task ownership for pickup.
- No engine implementation, build or runtime proof was performed.
- Charge interpolation, rifle cadence and several movement defaults remain open.
