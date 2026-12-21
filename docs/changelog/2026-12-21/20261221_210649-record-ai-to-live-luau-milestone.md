# Record AI to live Luau milestone

## Task
- Session: work-a9247f2ca89b
- Owner: lua-creator-milestone
- User context: ctx-571ffb1067f9

## Changes
- Added docs/gold/2026-12-21-ai-to-live-luau-creation.md.
- Linked it from the code editor specification.
- Recorded reported hot-reload crash in issue-d130ab3e3277.

## Decision record
- Problem: Positive user feedback and the reported crash needed a durable record.
- Options: Leaving the feedback in chat loses the design lesson. Calling it
  fully proven would exceed the available evidence. A gold reference with
  explicit evidence limits was chosen.
- Why: Preserve the milestone and keep reload reliability visible.
- Falsifiable check: A pinned in-game edit reloads the script without crashing.
- Rollback: Remove the new gold note and its link if needed.

## Validation
- Documentation and issue intake only.
- No matching crash report or run was verified. No build was requested.
