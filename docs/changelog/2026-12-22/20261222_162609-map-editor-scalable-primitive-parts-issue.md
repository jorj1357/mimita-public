# Map Editor scalable primitive parts issue

- Date: 2026-12-22
- Owner: map-parts-issue
- Status: complete
- Scope: issue intake and implementation handoff only
- Issue: issue-5810e023e925

## Decision record

The user requested independently scaled, collidable map parts. The entity editor spec already lists several shapes, but runtime coverage is unverified. A broad creator-workflow issue mentions the same shapes.

1. Expanding only the broad issue was rejected because it obscures per-shape acceptance.
2. A focused issue with an implementation and runtime proof prompt was chosen.

Reuse existing map and physics owners. The implementing agent must update the spec before cross-owner changes. The decision is falsifiable by checking that every listed shape can be placed, scaled, saved, reopened and physically tested in the live editor.

## Changes

Created issue-5810e023e925 with the verbatim request, acceptance criteria and implementation prompt. Related issues are issue-df8a47013261 and issue-565902eed8a7.

## Evidence

Issue intake and suggestion commands succeeded. No game code, build or runtime behavior was changed or verified. Other working-tree changes were pre-existing and remain untouched.
