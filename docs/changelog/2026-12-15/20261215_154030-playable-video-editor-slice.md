# Playable video editor slice

- Session ID: session-20261215-154024
- Date: 2026-12-15
- Status: specification only
- User context: `ctx-fa261d0ec43f`

## Decision record

- Problem and evidence: the Creator Studio and video editor specs describe a broad target. Source inspection found queued video project creation, replay addition and opening, but did not establish the complete interactive flow.
- Options considered
  1. Build every workspace first — rejected because the player cannot evaluate a finished video workflow early.
  2. Start with a replay-to-music editing slice — chosen.
- Why this option: it gives the creator a local video to watch and exercises shared navigation and project persistence.
- Falsifiable check: the specified 10-second example reopens with identical edits and exports 600 frames at 60 fps with aligned audio.

## Changes

- `docs/specs/creator-tools/video-editor.md` defines the proposed flow, reuse map, rule R-VIDEO-SLICE-01 and acceptance session.
- `docs/specs/creator-tools/creator-studio.md` links the video milestone to the shared dashboard and records the video-first decision.

## Validation

- Focused documentation and specification review against the replay project command and store.
- `git diff --check` passed for both specs.
- No source or configuration changes. No build, runtime, export or human interaction proof was performed.
- Proposed defaults and panel arrangement remain subject to interaction review.

