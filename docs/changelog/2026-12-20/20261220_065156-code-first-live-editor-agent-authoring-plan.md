# Code-first live editor agent authoring plan

- Session ID: work-3188398ce6a4
- Owner: codex-creative-agent-bridge-issue
- Issue: issue-da1892ae15d6
- Status: plan ready, implementation open

# Decision record

The user needs agents to author worlds and edit the open Luau buffer visibly. The live journal proved a command can be delivered and that hi ran, while the current editor buffer remains separate from saved files.

1. Disk-only edits were rejected because they cannot safely read or replace unsaved text.
2. Arbitrary engine calls were rejected because they bypass editor permissions and undo.
3. A shared scoped operation interface was chosen to reuse the existing command channel, editor and project owners.

The falsifiable check is a live agent edit visible in the open editor, followed by matching save/reload hashes and a physical rope scene that survives restart. Revert the documentation additions and release the planning issue links if the plan is withdrawn.

# Changes

- Added docs/handoffs/2026-12-20-creative-agent-authoring-bridge.md with the implementation and proof contract.
- Added the Code-first agent authoring decision to docs/specs/creator-tools/code-editor.md.
- Created issue-da1892ae15d6 with eight dependency-linked tasks and linked its final acceptance task to the Creative Platform and Map Editor issues.

# Verification

- Issue readiness reported 10/10 and plan_ready.
- Existing run 20261220_063138 recorded hi and completed a read-only mapeditor status command.
- No engine code changed or built. Live agent editing and rope behavior remain implementation work.
