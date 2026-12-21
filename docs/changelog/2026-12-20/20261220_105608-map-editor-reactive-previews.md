# Map editor reactive previews

- Session ID: map-editor-preview
- Owner: map-editor-preview
- Date: 2026-12-20 10:56 EST
- Issue: issue-848a5ba01470
- Status: Documentation only

## Changes

Appended the verbatim request and a proposal for mapeditor_previewbox, screen-space AABBs, selected/hovered/held states, grouped model bounds and custom cursors. Recorded live acceptance checks and an open question about the first pulse tick.

## Decision record

The existing map editor issue tracks feature slices. A separate issue would split the requested workflow. The proposal preserves the existing GUI architecture and leaves renderer ownership and exact pulse tuning for review. The check is that the linked issue contains the original request and acceptance criteria. No engine behavior has been implemented.

## Verification

Confirmed the generated issue contains the appended proposal. No code or configuration changed. Runtime and visual proof remain open.
