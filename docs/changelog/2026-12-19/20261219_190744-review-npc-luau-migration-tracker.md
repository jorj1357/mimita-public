# Review NPC Luau migration tracker

- Session ID: session-63ee883487df
- Owner: codex-npc-tracker
- Status: complete

# Requested behavior

Identify existing trackers for standalone Luau TDM and expressive NPC behavior.

# Decision record

Problem: NPC migration and standalone TDM coverage are spread across issues.
Options considered: A new umbrella issue would duplicate existing migration work. Reusing the NPC migration issue preserves its history.
Chosen: Append proposed acceptance criteria to issue-b3d7a9a0efb8 and identify the separate TDM variant issue.
Check: The issue discussion contains the proposal and links to the related issue by ID.
Rollback: Append a correction to the issue discussion if its scope is misidentified.

# Specification alignment

Reviewed docs/specs/npc-behavior/npc-behavior.md and docs/specs/mods/luau-scripting.md.

# Changes

Added user context and a suggestion to the shared coordination brain. No source or configuration changes. Existing unrelated working-tree changes were preserved.

# Validation

Context and suggestion commands returned success. No build or runtime test was performed.

# Human acceptance

Pending implementation and playtesting.
