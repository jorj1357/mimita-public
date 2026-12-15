# NPC Luau exhaustive audit prompt

- Time `2026-12-15T15:29:28Z`
- Issue `issue-b3d7a9a0efb8`

## Decision record

The user needs a new agent to trace every NPC decision in the repository and record the migration and proof plan in the existing issue. Earlier notes group policy owners by domain and leave individual branches unverified.

Considered a brief request to search for NPC names. That would miss indirect mode, shared actor and fallback decisions. A complete audit prompt with a coverage ledger, per-branch rows and search evidence was chosen so the next agent can reconcile its findings with the repository.

The result is falsifiable if any discovered decision site lacks a disposition or a mapped replacement and proof plan. The prompt also requires the agent to report unreviewed paths and unresolved dispatch.

## Changes and evidence

- Added `docs/handoffs/2026-12-15-npc-luau-exhaustive-audit-prompt.md` and appended its complete text and the user's request to `issue-b3d7a9a0efb8`.
- Inspected `devscripts/scenarios/user/scenario-20261215_152103.jsonl` read only. It has 9,232 client ticks, 9,231 server ticks, a valid footer and one actor identity. Both tick sequences advance by one within each track. The recording has no opponent or squad examples and its header has no journal path.
- Verified the complete prompt text appears in the issue. The next agent still needs to inspect individual movement segments and establish any claimed action-to-outcome links.
- Reviewed the prompt against `docs/skills/spec-behavior-review-v1.md`. The source audit and runtime proof remain open. No game behavior, build or human acceptance changed.
