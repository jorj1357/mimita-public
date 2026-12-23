# RPG editor workflow assessment

Session: rpg-workflow-review  
Date: 2026-12-22

## Scope

Reviewed the reported RPG authoring blockers against source and specifications. No engine behavior changed.

## Findings

- `src/mapeditor/map-editor-projects.cpp:55` creates a starter actor zone, a 60 × 60 × 0.5 floor with an empty material, and a player spawn. The source of the reported green team markers remains unverified.
- `docs/specs/gui/guiv2.md:1522` specifies topmost hovered scroll ownership. The reported failure needs live verification.
- Reload continuity and live transform reports require a pinned RPG session to establish the first failing owner.

## Decision record

The reported workflow is blocked by scrolling and loss of editor continuity. Considered adding more RPG features first, which would leave these blockers in place. Recommend restoring shared editor interaction and session continuity first, then proving a healing pool in a minimal world. Check whether a creator can edit, reload, and play that world without losing work.

## Issue records

- [Minimal starter world](../../issues/bug/20261222-create-minimal-starter-worlds-without-hidden-mod-issue-0c4715a0004c.md)
- [Reload continuity](../../issues/bug/20261222-preserve-map-editor-session-across-hot-reload-issue-d73c3dfb4d78.md)
- Existing issues updated for scroll ownership, object insertion, live transforms and feature proof.

## Evidence

Source inspection and user screenshot/report only. No matching live RPG session was identified. No build or runtime behavior was verified. No engine source or configuration was changed.
